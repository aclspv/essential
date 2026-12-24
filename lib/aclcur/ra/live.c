/*
 * Copyright 2026 dalmurii
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 * See the LICENSE file for the full text, including LLVM Exceptions.
 */

#include <stdio.h>
#include <stdlib.h>

#include "../lbl/dom.h"

#include "./live.h"
#include "./ra_i.h"

#include "../util.h"
#include "../common.h"
#include "../class.h"
#include "../flag0.h"
#include "../lbl.h"
#include "../idmap.h"

#include <aclctx/err.h>
#include <aclctx/id.h>
#include <aclmem.h>
#include <ae2f/cc/fnpretty.h>
#include <ae2f/cc/qualifier.h>
#include <util/log.h>

/* ================================================================== */
/* value interning                                                     */
/* ================================================================== */

/** return the value index of c_vid, appending {c_vid, c_def_idx, c_def_lbl}
 * when absent. an entry that already exists keeps the def info it was first
 * interned with, so a def scanned before its use is never overwritten by the
 * use's empty (0, 0). returns ACLCUR_RA_NIL on allocation failure. */
static aclspv_wrd_t	s_ra_val_intern(
		struct aclcur_ra* ae2f_restrict wr_ra,
		aclspv_vid_t		c_vid,
		aclspv_wrd_t		c_def_idx,
		aclcur_lblid_t		c_def_lbl,
		h_aclspv_ctx_t	h_ctx) {
	aclspv_wrd_t i = aclcur_ra_val_find(wr_ra, c_vid);
	aclcur_ra_val_t* p;

	/** the error rides on m_val's own context, set by aclmem_init. */
	(void)h_ctx;

	if(i != ACLCUR_RA_NIL)
		return i;

	if(s_aclmem_cgrow2(
				&wr_ra->m_val
				, wr_ra->m_nval + 1
				, sizeof(aclcur_ra_val_t)
				, ACLSPV_COMPILE_ALLOC_FAILED))
		return ACLCUR_RA_NIL;

	p = (aclcur_ra_val_t* ae2f_restrict)wr_ra->m_val.m_p;

	p[wr_ra->m_nval].m_vid		= c_vid;
	p[wr_ra->m_nval].m_def_idx	= c_def_idx;
	p[wr_ra->m_nval].m_def_lbl	= c_def_lbl;

	(void)++wr_ra->m_nval;

	return wr_ra->m_nval - 1;
}

/* ================================================================== */
/* def / use classification                                            */
/* ================================================================== */

/** is rd_p a def node — one that produces a value referenced downstream?
 *
 * the universal value-node convention: m_val == m_id and the VALUE flag. the
 * class list is the producing set; a load-attached phi member carries the
 * store's value in m_val (not its own id), so the m_val == m_id test drops it
 * and only the standalone phi head counts. */
static aclspv_bool_t	s_ra_is_def(const aclcur_t* ae2f_restrict rd_p) {
	if(!rd_p->m_val || rd_p->m_val != rd_p->m_id)
		return 0;

	if(!(rd_p->m_flag0 & aclcur_flag0(ACLCUR_FLAG0_VALUE)))
		return 0;

	switch(rd_p->m_class) {
		case ACLCUR_OP1:
		case ACLCUR_OP2:
		case ACLCUR_OP3:
		case ACLCUR_OPX:
		case ACLCUR_LOAD:
		case ACLCUR_PHI:
			return 1;
		default:
			return 0;
	}
}

/** set the use bits of every value operand of node h_p, in the block h_p was
 * carved into. an operand is a use when it resolves (through the id map) to a
 * node carrying the VALUE flag; the used value is that node's m_val. a constant
 * or a raw id resolves to nothing and is skipped. returns 1 on allocation
 * failure.
 *
 * a raw opx operand that happens to resolve to a value node is counted as a
 * use — conservative, and the split is not stored per link node. */
static aclspv_bool_t	s_ra_use_node(
		struct aclcur_ra* ae2f_restrict wr_ra,
		h_aclcur_t		h_p,
		aclspv_id_t* ae2f_restrict	wr_ops,
		aclspv_wrd_t		c_cap,
		h_aclspv_ctx_t	h_ctx) {
	aclspv_id_t* ae2f_restrict	ops = wr_ops;
	aclspv_wrd_t			nops = 0;
	aclspv_wrd_t			k;
	aclspv_wrd_t			blk;
	aclspv_wrd_t*			row;

	switch(h_p->m_class) {
		case ACLCUR_OP1:
			ops[nops++] = h_p->m_d.m_op.m_o[0];
			break;

		case ACLCUR_OP2:
			ops[nops++] = h_p->m_d.m_op.m_o[0];
			ops[nops++] = h_p->m_d.m_op.m_o[1];
			break;

		case ACLCUR_OP3:
			ops[nops++] = h_p->m_d.m_op.m_o[0];
			ops[nops++] = h_p->m_d.m_op.m_o[1];
			ops[nops++] = h_p->m_d.m_op.m_o[2];
			break;

		case ACLCUR_ST:
			/** OpStore: [o0]=pointer, [o1]=value. */
			ops[nops++] = h_p->m_d.m_op.m_o[1];
			break;

		case ACLCUR_LOAD:
			/** the load's address is a value operand; the loaded
			 * value itself is the load's def, handled elsewhere. */
			ops[nops++] = h_p->m_d.m_load.m_addr;
			break;

		case ACLCUR_STORE:
			/** the stored value lives in the base m_val, not the store union. */
			ops[nops++] = h_p->m_val;
			break;

		case ACLCUR_JC:
			ops[nops++] = h_p->m_d.m_jc.m_cond;
			break;

		case ACLCUR_SW:
			ops[nops++] = h_p->m_d.m_sw.m_sel;
			break;

		case ACLCUR_PHI:
			/** each member carries one incoming-edge value. */
			ops[nops++] = h_p->m_d.m_phi.m_val;
			break;

		case ACLCUR_RET:
			/** the returned value (m_val on a terminator is a use). */
			ops[nops++] = h_p->m_val;
			break;

		case ACLCUR_OPX: {
			aclspv_wrd_t idx = h_p->m_d.m_opx.m_o_head;

			/** wr_ops is sized for the largest operand list in the graph,
			 * so the chain is walked whole (c_cap is the bound only when a
			 * caller sized it short). */
			while(idx && nops < c_cap) {
				h_aclcur_t mbr = aclcur_get_node_idx(idx, h_ctx);

				if(!mbr || mbr->m_class != ACLCUR_OPX_MBR)
					break;

				ops[nops++] = mbr->m_d.m_opx_mbr.m_operand;
				idx = mbr->m_d.m_opx_mbr.m_nxt;
			}
			break;
		}

		default:
			break;
	}

	if(!nops)
		return 0;

	blk = aclcur_ra_blk_find(wr_ra, h_p->m_lbl);

	/** the operand slots are independent; reversed. */
	for(k = nops; k --> 0; ) {
		aclspv_id_t o = ops[k];
		aclcur_idx_t idx;
		h_aclcur_t q;
		aclspv_wrd_t vidx;

		if(!o)
			continue;

		idx = aclcur_idmap_get(h_ctx, o);

		if(idx == ACLCUR_IDX_INVAL)
			continue;

		q = aclcur_get_node_idx(idx, h_ctx);

		if(!q)
			continue;

		if(!(q->m_flag0 & aclcur_flag0(ACLCUR_FLAG0_VALUE)))
			continue;

		vidx = s_ra_val_intern(wr_ra, q->m_val, 0, 0, h_ctx);

		if(vidx == ACLCUR_RA_NIL)
			return 1;

		if(blk != ACLCUR_RA_NIL) {
			row = aclcur_ra_bs(wr_ra->m_use, blk, wr_ra->m_words);
			s_ra_bit_set(row, vidx);
		}
	}

	return 0;
}

/* ================================================================== */
/* block enumeration                                                   */
/* ================================================================== */

/** append every ACLCUR_LBL node, in cursor order, to wr_ra->m_blk. */
static aclspv_compile_t	s_ra_blocks(
		struct aclcur_ra* ae2f_restrict wr_ra,
		h_aclspv_ctx_t	h_ctx) {
	aclspv_wrd_t i;

	/** REVERSE POST-ORDER, when the dominance bundle is here to give it.
	 *
	 * the order does not change the ANSWER — the fixpoint is monotone either
	 * way — but it changes how many rounds it takes. visiting in arbitrary
	 * order let a 3838-block body need 964 rounds of nblk*words work; in RPO a
	 * reducible graph converges in about two. that was the whole cost of the
	 * analysis on a large shader.
	 *
	 * the bundle may be absent (the analysis runs without FLAG0_DOM), and then
	 * this falls back to the cursor order the fixpoint used before. */
	if(aclcur_dom_ready(h_ctx) && h_ctx->m_dom.m_blk.m_p) {
		const aclcur_dom_blk_t* d
			= (const aclcur_dom_blk_t*)h_ctx->m_dom.m_blk.m_p;
		aclspv_wrd_t n = h_ctx->m_dom.m_num_blk;
		x_aclspv_vec order;

		/** rpo number -> block index, so the emit is one pass rather than a
		 * scan per block. */
		aclmem_init(&order, h_ctx);

		if(s_aclmem_cgrow2(
					&order
					, n ? n : 1u
					, sizeof(aclspv_id_t)
					, ACLSPV_COMPILE_ALLOC_FAILED)) {
			aclmem_fini(&order);
			return h_ctx->m_err;
		}

		{
			aclspv_id_t* ae2f_restrict p_order = (aclspv_id_t*)order.m_p;
			aclspv_wrd_t b;
			aclspv_wrd_t k;

			for(b = 0; b < n; ++b) {
				/** an unreached block has no rpo (ACLCUR_DOM_NIL): it emits
				 * nothing, so it is not analysed, and it must not claim a
				 * slot. */
				if(d[b].m_rpo != ACLCUR_DOM_NIL && d[b].m_rpo < n)
					p_order[d[b].m_rpo] = d[b].m_id;
			}

			for(k = 0; k < n; ++k) {
				/** a hole means fewer reachable blocks than n. */
				unless(p_order[k])
					continue;

				if(s_aclmem_cgrow2(
							&wr_ra->m_blk
							, wr_ra->m_nblk + 1
							, sizeof(aclspv_id_t)
							, ACLSPV_COMPILE_ALLOC_FAILED)) {
					aclmem_fini(&order);
					return h_ctx->m_err;
				}

				((aclspv_id_t* ae2f_restrict)wr_ra->m_blk.m_p)[wr_ra->m_nblk]
					= p_order[k];

				(void)++wr_ra->m_nblk;
			}
		}

		aclmem_fini(&order);

		/** a block with no rpo (unreached from the root) is not analysed. */
		return h_ctx->m_err;
	}

	for(i = h_ctx->m_num_cursor; i --> 0; ) {
		h_aclcur_t p = &s_get_buf(h_ctx)[i];

		if(p->m_class != ACLCUR_LBL)
			continue;

		if(s_aclmem_cgrow2(
					&wr_ra->m_blk
					, wr_ra->m_nblk + 1
					, sizeof(aclspv_id_t)
					, ACLSPV_COMPILE_ALLOC_FAILED))
			return h_ctx->m_err;

		((aclspv_id_t* ae2f_restrict)wr_ra->m_blk.m_p)[wr_ra->m_nblk]
			= p->m_id;

		(void)++wr_ra->m_nblk;
	}

	return ACLSPV_COMPILE_OK;
}

/* ================================================================== */
/* successors                                                           */
/* ================================================================== */

/** append one successor label id to the growable successor vec. skips a 0.
 * returns 1 on allocation failure. */
static aclspv_bool_t	s_ra_succ_push(
		x_aclspv_vec* ae2f_restrict rw_succ,
		aclcur_lblid_t		c_lbl,
		h_aclspv_ctx_t	h_ctx) {
	aclspv_wrd_t n = (aclspv_wrd_t)(
			rw_succ->m_sz / (aclspv_wrd_t)sizeof(aclspv_id_t));

	/** the error rides on the vec's own context. */
	(void)h_ctx;

	if(!c_lbl)
		return 0;

	if(s_aclmem_cgrow2(
				rw_succ
				, n + 1
				, sizeof(aclspv_id_t)
				, ACLSPV_COMPILE_ALLOC_FAILED))
		return 1;

	((aclcur_lblid_t* ae2f_restrict)rw_succ->m_p)[n] = c_lbl;

	return 0;
}

/** the successor label ids of block c_blk: the branch targets of the block's
 * tail node, plus a conservative fall-through edge (the next label in cursor
 * order) when the tail is not a terminator. appends them to rw_succ (a growable
 * vec of aclspv_id_t) so a switch with any number of cases is covered whole —
 * a capped buffer would drop edges and under-approximate liveness, the unsafe
 * direction. returns 1 on allocation failure.
 *
 * the tail is p_lbl[m_nop - 1], the block's last node — the same access
 * lbl/dfs.c and lbl/reach.c use. a block whose tail is J / JC / SW branches to
 * its targets; RET and UNREACHABLE terminate; anything else falls through. */
static aclspv_bool_t	s_ra_succ(
		struct aclcur_ra* ae2f_restrict wr_ra,
		aclspv_wrd_t		c_blk,
		x_aclspv_vec* ae2f_restrict rw_succ,
		h_aclspv_ctx_t		h_ctx) {
	h_aclcur_t p_lbl = aclcur_get_node(
			((const aclcur_lblid_t* ae2f_restrict)wr_ra->m_blk.m_p)[c_blk]
			, h_ctx);
	h_aclcur_t p_tail;

	if(!p_lbl || p_lbl->m_class != ACLCUR_LBL)
		return 0;

	p_tail = aclcur_lbl_tail1(p_lbl);

	/** what the block's tail does is aclcur_term's answer, so every
	 * terminator (`OpEmitMeshTasksEXT` included) is seen here. an empty
	 * block has no tail — that is NONE, the fall-through of the default
	 * below, as it was when the label itself was read as its tail. */
	switch(p_tail ? aclcur_term_of(p_tail)
			: (aclspv_wrd_t)ACLCUR_TERM_NONE) {
		case ACLCUR_TERM_J:
			if(s_ra_succ_push(rw_succ, p_tail->m_d.m_j.m_lbl, h_ctx))
				return 1;
			break;

		case ACLCUR_TERM_JC:
			if(s_ra_succ_push(rw_succ, p_tail->m_d.m_jc.m_lbl_true, h_ctx))
				return 1;
			if(s_ra_succ_push(rw_succ, p_tail->m_d.m_jc.m_lbl_false, h_ctx))
				return 1;
			if(p_tail->m_d.m_jc.m_merge
					&& s_ra_succ_push(rw_succ, p_tail->m_d.m_jc.m_merge, h_ctx))
				return 1;
			if(p_tail->m_d.m_jc.m_continue
					&& s_ra_succ_push(rw_succ, p_tail->m_d.m_jc.m_continue, h_ctx))
				return 1;
			break;

		case ACLCUR_TERM_SW: {
			aclspv_wrd_t ci = p_tail->m_d.m_sw.m_cases_head;

			if(p_tail->m_d.m_sw.m_default
					&& s_ra_succ_push(rw_succ, p_tail->m_d.m_sw.m_default, h_ctx))
				return 1;
			if(p_tail->m_d.m_sw.m_merge
					&& s_ra_succ_push(rw_succ, p_tail->m_d.m_sw.m_merge, h_ctx))
				return 1;

			while(ci) {
				h_aclcur_t pc = aclcur_get_node_idx(ci, h_ctx);

				if(!pc || pc->m_class != ACLCUR_SW_CASE)
					break;

				if(s_ra_succ_push(rw_succ, pc->m_d.m_sw_case.m_lbl, h_ctx))
					return 1;

				ci = pc->m_d.m_sw_case.m_nxt;
			}
			break;
		}

		case ACLCUR_TERM_RET:
		case ACLCUR_TERM_UNREACHABLE:
		case ACLCUR_TERM_EMIT:
		case ACLCUR_TERM_RAY_IGNORE:
		case ACLCUR_TERM_RAY_TERMINATE:
			/** terminal. */
			break;

		case ACLCUR_TERM_NONE:
		default: {
			/** fall-through: scan past the block's span for the next
			 * label. a spurious edge only adds liveness, which the
			 * interference consumers absorb. the scan is forward on
			 * purpose: it wants the NEXT label, not the previous one. */
			aclcur_idx_t lbl_idx = aclcur_idmap_get(h_ctx, p_lbl->m_id);
			aclcur_idx_t t;

			if(lbl_idx != ACLCUR_IDX_INVAL) {
				t = lbl_idx + p_lbl->m_d.m_lbl.m_nop;

				while(t < h_ctx->m_num_cursor) {
					h_aclcur_t q = &s_get_buf(h_ctx)[t];

					if(q->m_class == ACLCUR_LBL) {
						if(s_ra_succ_push(rw_succ, q->m_id, h_ctx))
							return 1;
						break;
					}
					(void)++t;
				}
			}
			break;
		}
	}

	return 0;
}

/* ================================================================== */
/* the build                                                            */
/* ================================================================== */

aclspv_compile_t	aclcur_ra_live_build(
		struct aclcur_ra* ae2f_restrict wr_ra,
		h_aclspv_ctx_t	h_ctx) {
	aclspv_wrd_t words;
	aclspv_wrd_t i;
	aclspv_wrd_t b;

	ae2f_ifezerr(h_ctx)
		return ACLSPV_COMPILE_OK;

	/** nothing carved: nothing to analyse. */
	if(!h_ctx->m_num_cursor)
		return ACLSPV_COMPILE_OK;

	/** the bundle's vecs carry the context allocator: a zeroed vec would
	 * deref a null allocator on its first grow or calloc. initialise each. */
	aclmem_init(&wr_ra->m_val, h_ctx);
	aclmem_init(&wr_ra->m_blk, h_ctx);
	aclmem_init(&wr_ra->m_use, h_ctx);
	aclmem_init(&wr_ra->m_def, h_ctx);
	aclmem_init(&wr_ra->m_live_in, h_ctx);
	aclmem_init(&wr_ra->m_live_out, h_ctx);
	aclmem_init(&wr_ra->m_live, h_ctx);

	/** 1. the blocks. */
	ae2f_ifnezerr_strict(s_ra_blocks(wr_ra, h_ctx))
		return h_ctx->m_err;

	/** 2. the bitset stride: the node count upper-bounds the value count. */
	words = aclcur_ra_wds(h_ctx->m_num_cursor);
	wr_ra->m_words = words;

	/** 3. the per-block bitsets, zeroed. */
	{
		aclspv_wrd_t n = wr_ra->m_nblk * words;

		if(s_aclmem_calloc2(&wr_ra->m_use, n ? n : 1, sizeof(aclspv_wrd_t), ACLSPV_COMPILE_ALLOC_FAILED)
		|| s_aclmem_calloc2(&wr_ra->m_def, n ? n : 1, sizeof(aclspv_wrd_t), ACLSPV_COMPILE_ALLOC_FAILED)
		|| s_aclmem_calloc2(&wr_ra->m_live_in, n ? n : 1, sizeof(aclspv_wrd_t), ACLSPV_COMPILE_ALLOC_FAILED)
		|| s_aclmem_calloc2(&wr_ra->m_live_out, n ? n : 1, sizeof(aclspv_wrd_t), ACLSPV_COMPILE_ALLOC_FAILED)
		|| s_aclmem_calloc2(&wr_ra->m_live, n ? n : 1, sizeof(aclspv_wrd_t), ACLSPV_COMPILE_ALLOC_FAILED))
			return h_ctx->m_err;
	}

	/** 4a. defs first: every def node's value is interned with its real block
	 * before any use can intern the same value with empty metadata. a def's
	 * m_val is its own unique id, so no two def nodes collide, and the order
	 * does not matter; reversed. */
	for(i = h_ctx->m_num_cursor; i --> 0; ) {
		h_aclcur_t p = &s_get_buf(h_ctx)[i];

		if(s_ra_is_def(p)) {
			aclspv_wrd_t vidx = s_ra_val_intern(wr_ra, p->m_val, i, p->m_lbl, h_ctx);
			aclspv_wrd_t blk;

			if(vidx == ACLCUR_RA_NIL)
				return ACLSPV_COMPILE_ALLOC_FAILED;

			blk = aclcur_ra_blk_find(wr_ra, p->m_lbl);

			if(blk != ACLCUR_RA_NIL)
				s_ra_bit_set(aclcur_ra_bs(wr_ra->m_def, blk, words), vidx);
		}
	}

	/** 4b. uses: idempotent bit-setting, and every value-node operand now
	 * resolves to a def already interned in 4a. reversed.
	 *
	 * the operand scratch is sized from the graph: the largest operand list
	 * any node names (a fixed op's 3 slots, or an OPX chain's length). */
	{
		aclspv_wrd_t c_opnd_cap = 3u;
		aclspv_id_t* p_opnd;
		aclspv_bool_t c_err = 0;
		aclspv_wrd_t j;

		for(j = h_ctx->m_num_cursor; j --> 0; ) {
			h_aclcur_t p = &s_get_buf(h_ctx)[j];

			if(p->m_class == ACLCUR_OPX && p->m_d.m_opx.m_num > c_opnd_cap)
				c_opnd_cap = p->m_d.m_opx.m_num;
		}

		aclmem_init(&h_ctx->m_ra_opnd, h_ctx);

		if(s_aclmem_calloc2(&h_ctx->m_ra_opnd, c_opnd_cap, sizeof(aclspv_id_t), ACLSPV_COMPILE_ALLOC_FAILED))
			return h_ctx->m_err;

		p_opnd = (aclspv_id_t* ae2f_restrict)h_ctx->m_ra_opnd.m_p;

		for(i = h_ctx->m_num_cursor; i --> 0; ) {
			h_aclcur_t p = &s_get_buf(h_ctx)[i];

			if(s_ra_use_node(wr_ra, p, p_opnd, c_opnd_cap, h_ctx)) {
				c_err = 1;
				break;
			}
		}

		if(c_err)
			return ACLSPV_COMPILE_ALLOC_FAILED;
	}

	/** 5. successors (precomputed once) and the liveness fixpoint. */
	{
		x_aclspv_vec soff = { 0, };
		x_aclspv_vec sblk = { 0, };
		aclspv_wrd_t sn = 0;
		aclspv_wrd_t* psoff;
		const aclspv_wrd_t* psblk;
		aclspv_wrd_t* p_in;
		aclspv_wrd_t* p_out;
		aclspv_wrd_t* p_use;
		aclspv_wrd_t* p_def;
		aclspv_wrd_t guard = 0;
		aclspv_wrd_t maxg;
		aclspv_bool_t changed;

		aclmem_init(&soff, h_ctx);
		aclmem_init(&sblk, h_ctx);

		if(s_aclmem_cgrow2(&soff, wr_ra->m_nblk + 1, sizeof(aclspv_wrd_t), ACLSPV_COMPILE_ALLOC_FAILED)) {
			aclmem_fini(&soff);
			aclmem_fini(&sblk);
			return h_ctx->m_err;
		}

		psoff = (aclspv_wrd_t* ae2f_restrict)soff.m_p;
		psoff[0] = 0;

		/** forward on purpose, unlike the other reversed scans: this loop
		 * builds the offset table, so psoff[b] .. psoff[b + 1] must bracket
		 * exactly block b's successors, and appending in block order is what
		 * makes that bracket true. a reversed pass would lay the successors
		 * out block-reversed and the dataflow's range walk would read the
		 * wrong — or an empty — span. the inner per-block walk stays
		 * reversed: within one block the successor order does not matter. */
		for(b = 0; b < wr_ra->m_nblk; ++b) {
			x_aclspv_vec succ = { 0, };
			aclspv_wrd_t ns;
			aclspv_wrd_t k;

			aclmem_init(&succ, h_ctx);

			if(s_ra_succ(wr_ra, b, &succ, h_ctx)) {
				aclmem_fini(&succ);
				aclmem_fini(&soff);
				aclmem_fini(&sblk);
				return h_ctx->m_err;
			}

			ns = (aclspv_wrd_t)(
					succ.m_sz / (aclspv_wrd_t)sizeof(aclspv_id_t));

			for(k = ns; k --> 0; ) {
				aclspv_wrd_t sb = aclcur_ra_blk_find(
						wr_ra
						, ((aclspv_id_t* ae2f_restrict)succ.m_p)[k]);

				if(sb == ACLCUR_RA_NIL)
					continue;

				if(s_aclmem_cgrow2(&sblk, sn + 1, sizeof(aclspv_wrd_t), ACLSPV_COMPILE_ALLOC_FAILED)) {
					aclmem_fini(&succ);
					aclmem_fini(&soff);
					aclmem_fini(&sblk);
					return h_ctx->m_err;
				}

				((aclspv_wrd_t* ae2f_restrict)sblk.m_p)[sn] = sb;
				(void)++sn;
			}

			aclmem_fini(&succ);

			psoff[b + 1] = sn;
		}

		psblk = (const aclspv_wrd_t* ae2f_restrict)sblk.m_p;
		p_in	= (aclspv_wrd_t* ae2f_restrict)wr_ra->m_live_in.m_p;
		p_out	= (aclspv_wrd_t* ae2f_restrict)wr_ra->m_live_out.m_p;
		p_use	= (aclspv_wrd_t* ae2f_restrict)wr_ra->m_use.m_p;
		p_def	= (aclspv_wrd_t* ae2f_restrict)wr_ra->m_def.m_p;

		maxg = wr_ra->m_nblk * (words + 2) + 16;

		/** the backward fixpoint:
		 *   live_out(B) = union of live_in(succ(B))
		 *   live_in(B)  = use(B) union (live_out(B) minus def(B))
		 * monotone from the empty set, so it converges within
		 * nblk * words + 1 iterations; the guard is only a backstop. */
		do {
			changed = 0;
			(void)++guard;

			for(b = wr_ra->m_nblk; b --> 0; ) {
				aclspv_wrd_t w;
				aclspv_wrd_t* lo = p_out + b * words;
				aclspv_wrd_t* li = p_in + b * words;
				aclspv_wrd_t* u	= p_use + b * words;
				aclspv_wrd_t* d	= p_def + b * words;

				aclmemzero(lo, words * (aclspv_wrd_t)sizeof(aclspv_wrd_t));

				for(i = psoff[b + 1]; i --> psoff[b]; ) {
					const aclspv_wrd_t* lsi = p_in + psblk[i] * words;

					for(w = words; w --> 0; )
						lo[w] |= lsi[w];
				}

				for(w = words; w --> 0; ) {
					aclspv_wrd_t ni = u[w] | (lo[w] & ~d[w]);

					if(ni != li[w]) {
						li[w] = ni;
						changed = 1;
					}
				}
			}
		} while(changed && guard < maxg);


		/** fold the interference membership set live = in | out | use | def. */
		{
			aclspv_wrd_t* p_lv = (aclspv_wrd_t* ae2f_restrict)wr_ra->m_live.m_p;

			for(b = wr_ra->m_nblk; b --> 0; ) {
				aclspv_wrd_t w;
				aclspv_wrd_t* li = p_in + b * words;
				aclspv_wrd_t* lo = p_out + b * words;
				aclspv_wrd_t* u	= p_use + b * words;
				aclspv_wrd_t* d	= p_def + b * words;
				aclspv_wrd_t* lv	= p_lv + b * words;

				for(w = words; w --> 0; )
					lv[w] = li[w] | lo[w] | u[w] | d[w];
			}
		}

		aclmem_fini(&soff);
		aclmem_fini(&sblk);
	}

	return ACLSPV_COMPILE_OK;
}
