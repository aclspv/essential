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
 * See the LICENSE file, including LLVM Exceptions.
 */

/** @file aclcur/ra/deadblk.c
 * the dead-block sweep: reachability from the function root, then a
 * fixed-point recount.
 *
 * WHAT DIES. a label is dead when no PATH enters it. a path edge is a
 * J target, a JC's true / false arm, a SW's default or a switch-case target,
 * and a loop's CONTINUE target (the latch's back edge is named only there).
 * a selection's MERGE operand is NOT an edge: it says "this is where the
 * shape rejoins", and every arm of a selection may return past the merge —
 * the block then exists only as a name. that is the exact shape an
 * always_inline body leaves behind, and it is why the merge is left out.
 *
 * the sweep counts the edges over the nodes that still exist and kills every
 * non-root label that lands on zero — tombstoning the label node, every node
 * of its block, and the switch-case entries its switches own (ACLCUR_RESERVED,
 * the same tombstone the emitter skips). with those nodes gone their own
 * edges are gone, so the count is redone until a round kills nothing. that is
 * the generality: the unreachable OpUnreachable block of a selection dies,
 * left with no arm path its merge dies too, and whatever only they reached
 * follows.
 *
 * A MERGE THAT DIES leaves its header's OpSelectionMerge dangling: SPIR-V
 * requires a selection header to name a merge block, and a merge block
 * belongs to ONE header ("already a merge block for another header"). so
 * each dying merge is replaced by a FRESH dead block (a label and an
 * OpUnreachable) inserted right before the function's last block: the last
 * block keeps its fall-off terminator position, and the fresh block is
 * reached by nothing else.
 *
 * NOT TOUCHED: the nodes' m_num_ref. the sweep counts edges itself, and the
 * emitter's power-off sweep and the value-flow queries keep seeing the counts
 * they expect.
 * */

#include "./deadblk.h"
#include "./ra.h"
#include "./ra_i.h"
#include "./stage.h"
#include "../class.h"
#include "../common.h"
#include "../flag0.h"
#include "../lbl.h"
#include "../sw.h"
#include "../jc.h"
#include "../j.h"

#include <aclmem.h>
#include <stdio.h>

#ifndef	__ACLSPV_RA_DEADBLK
#define	__ACLSPV_RA_DEADBLK	1
#endif

#if	__ACLSPV_RA_DEADBLK

/** the nodes a fresh dead merge block is made of: its label and its
 * OpUnreachable terminator. one constant for the count, the insert width,
 * the index translations and the m_nop that goes with it. */
#define	ACLCUR_DEADBLK_FRESH_NODES	2u

/** the most labels ONE node can contribute as path edges: a JC's true / false
 * arm and a loop's continue target. one more than the largest case, so a
 * caller never has to clamp. */
#define	ACLCUR_DEADBLK_MAX_EDGE_PER_NODE	4u

/** the reference the OpSelectionMerge that named a dying merge now holds on
 * the fresh dead block (the same one aclcur_cfg_jc would have added). */
#define	ACLCUR_DEADBLK_MERGE_REF	1u

/** the labels that are actually REACHED by a path: the arms of a conditional,
 * a jump target, the default and the cases of a switch — never a merge or a
 * continue operand, which is structural and says "this is where the shape
 * rejoins", not "this block exists". the merge of a selection all of whose
 * arms return is named only as the merge; it is reached by nobody. */
static aclspv_wrd_t s_arms_of(const aclcur_t* p, aclcur_id_t* c_ids, aclspv_wrd_t c_max) {
	aclspv_wrd_t n = 0;

	switch((enum ACLCUR_)p->m_class) {
		case ACLCUR_J:
			if(p->m_d.m_j.m_lbl && n < c_max)
				c_ids[n++] = p->m_d.m_j.m_lbl;
			break;

		case ACLCUR_JC:
			if(p->m_d.m_jc.m_lbl_true && n < c_max)
				c_ids[n++] = p->m_d.m_jc.m_lbl_true;
			if(p->m_d.m_jc.m_lbl_false && n < c_max)
				c_ids[n++] = p->m_d.m_jc.m_lbl_false;

			/** a LOOP's continue target is the one place the edge into the
			 * latch is named: the back-edge jump is in the latch's tail,
			 * not in the header. without it the whole latch looks unreached
			 * and a live loop is killed around its own back edge. a
			 * selection's merge is NOT an edge (the arms are the paths). */
			if(p->m_d.m_jc.m_continue && n < c_max)
				c_ids[n++] = p->m_d.m_jc.m_continue;
			break;

		case ACLCUR_SW:
			if(p->m_d.m_sw.m_default && n < c_max)
				c_ids[n++] = p->m_d.m_sw.m_default;
			break;

		case ACLCUR_SW_CASE:
			if(p->m_d.m_sw_case.m_lbl && n < c_max)
				c_ids[n++] = p->m_d.m_sw_case.m_lbl;
			break;

		case ACLCUR_RESERVED:
		case ACLCUR_LBL:
		case ACLCUR_REG:
		case ACLCUR_BOX:
		case ACLCUR_RET:
		case ACLCUR_LOAD:
		case ACLCUR_STORE:
		case ACLCUR_PHI:
		case ACLCUR_OP1:
		case ACLCUR_OP2:
		case ACLCUR_OP3:
		case ACLCUR_OPX:
		case ACLCUR_OPX_MBR:
		case ACLCUR_ST:
		case ACLCUR_UNREACHABLE:
		case ACLCUR_VTRACK:
		default:
			break;
	}

	return n;
}

/** is c_lbl one this sweep may judge: a non-root label of the buffer, or a
 * label that already died? returns 1 when an edge into it counts against the
 * target's liveness. an edge into the ROOT or into something that is not a
 * label of this buffer (a constant, an imported function id) says nothing
 * about any block. */
static aclspv_bool_t s_edge_counts(
		const aclcur_id_t*	rd_ids,
		aclspv_wrd_t		c_cap,
		aclcur_id_t		c_lbl) {
	aclspv_wrd_t k;

	for(k = 0; k < c_cap; ++k)
		if(rd_ids[k] == c_lbl)
			return 1;

	return 0;
}

/* THE MERGE HEADER of a dying selection.
 *
 * a selection whose arms all return past its merge has a merge block that is
 * unreachable; the sweep kills it. the header's OpSelectionMerge must still
 * name SOME block — SPIR-V rejects a conditional branch whose selection has
 * no merge ("Selection must be structured") — and it cannot reuse another
 * block: a merge belongs to ONE header ("already a merge block for another
 * header").
 *
 * so each dying merge gets a FRESH dead block: a label and an OpUnreachable
 * terminator, inserted right BEFORE the function's last block. keeping that
 * block last keeps the emit order and the fall-off terminator where they
 * were; the fresh block is reached by the OpSelectionMerge that names it and
 * by nothing else, so it is never a path edge of the sweep. */
static aclcur_id_t s_fresh_dead_merge(
		aclcur_stage_t*		wr_st,
		aclspv_wrd_t		c_at,
		aclcur_id_t		c_root_lbl,
		h_aclspv_ctx_t		h_ctx) {
	aclspv_wrd_t at;
	aclcur_t* p_lbl;
	aclcur_t* p_unr;
	aclcur_id_t c_id;
	aclcur_id_t c_unr;
	aclspv_wrd_t i;
	aclspv_wrd_t c_n_old = wr_st->m_n;

	at = aclcur_stage_insert(wr_st, c_at, ACLCUR_DEADBLK_FRESH_NODES);

	if(at == ACLCUR_IDX_INVAL)
		return 0;

	c_id = h_ctx->m_id_rsvd++;
	c_unr = h_ctx->m_id_rsvd++;

	p_lbl = aclcur_stage_at(wr_st, at);
	aclmemzero(p_lbl, sizeof(*p_lbl));
	p_lbl->m_class	= ACLCUR_LBL;
	p_lbl->m_id	= c_id;
	p_lbl->m_lbl	= c_id;
	p_lbl->m_d.m_lbl.m_nop		= ACLCUR_DEADBLK_FRESH_NODES;
	p_lbl->m_d.m_lbl.m_root		= c_root_lbl;
	p_lbl->m_d.m_lbl.m_pred_slot	= ACLCUR_IDX_INVAL;

	p_unr = aclcur_stage_at(wr_st, at + ACLCUR_DEADBLK_FRESH_NODES - 1u);
	aclmemzero(p_unr, sizeof(*p_unr));
	p_unr->m_class	= ACLCUR_UNREACHABLE;
	p_unr->m_id	= c_unr;
	p_unr->m_lbl	= c_id;

	/** the label needs the reference the OpSelectionMerge now holds, or the
	 * emitter's power-off sweep would elide it (nothing else names it). */
	p_lbl->m_num_ref = ACLCUR_DEADBLK_MERGE_REF;

	/** the insert shifted every node at or past c_at right by FRESH_NODES:
	 * the cursor-index chains (switch cases, OPX operands) are positional,
	 * translate them. */
	{
		aclcur_t* p = (aclcur_t*)wr_st->m_v.m_p;
		const aclspv_wrd_t n_new = c_n_old + ACLCUR_DEADBLK_FRESH_NODES;

		for(i = 0; i < n_new; ++i) {
			aclcur_t* q = &p[i];

			if(q->m_class == ACLCUR_SW) {
				if(q->m_d.m_sw.m_cases_head >= c_at)
					q->m_d.m_sw.m_cases_head += ACLCUR_DEADBLK_FRESH_NODES;
			}
			else if(q->m_class == ACLCUR_SW_CASE) {
				if(q->m_d.m_sw_case.m_nxt >= c_at)
					q->m_d.m_sw_case.m_nxt += ACLCUR_DEADBLK_FRESH_NODES;
			}
			else if(q->m_class == ACLCUR_OPX) {
				if(q->m_d.m_opx.m_o_head >= c_at)
					q->m_d.m_opx.m_o_head += ACLCUR_DEADBLK_FRESH_NODES;
			}
			else if(q->m_class == ACLCUR_OPX_MBR) {
				if(q->m_d.m_opx_mbr.m_nxt >= c_at)
					q->m_d.m_opx_mbr.m_nxt += ACLCUR_DEADBLK_FRESH_NODES;
			}
		}
	}

	wr_st->m_n = c_n_old + ACLCUR_DEADBLK_FRESH_NODES;
	return c_id;
}

/** a label died: a selection or switch that named it as its merge now points
 * at a fresh dead block instead. those fresh blocks are kept aside of the
 * sweep so the table it counts over does not see them. */
static void s_unname(
		aclcur_stage_t*		wr_st,
		aclspv_wrd_t		c_at,
		aclcur_id_t		c_lbl,
		aclcur_id_t		c_root_lbl,
		h_aclspv_ctx_t		h_ctx) {
	aclspv_bool_t c_more = 1;

	while(c_more) {
		aclcur_t* p_buf = (aclcur_t*)wr_st->m_v.m_p;
		aclspv_wrd_t i;
		aclspv_wrd_t c_n = wr_st->m_n;
		aclspv_bool_t c_hit = 0;

		for(i = 0; i < c_n; ++i) {
			aclcur_t* q = &p_buf[i];

			if((q->m_class == ACLCUR_JC && q->m_d.m_jc.m_merge == c_lbl)
					|| (q->m_class == ACLCUR_SW
						&& q->m_d.m_sw.m_merge == c_lbl)) {
				aclcur_id_t c_dead = s_fresh_dead_merge(
						wr_st, c_at, c_root_lbl, h_ctx);

				unless(c_dead)
					return;

				p_buf = (aclcur_t*)wr_st->m_v.m_p;
				q = &p_buf[i];

				if(q->m_class == ACLCUR_JC)
					q->m_d.m_jc.m_merge = c_dead;
				else
					q->m_d.m_sw.m_merge = c_dead;

				c_at += ACLCUR_DEADBLK_FRESH_NODES;
				c_hit = 1;
				break;
			}
		}

		if(!c_hit)
			c_more = 0;
	}
}

/** tombstone block c_lbl in the STAGED buffer: the label node, every node
 * that belongs to the block (its m_lbl is c_lbl), and the switch-case entries
 * its switches own. the slots keep their POSITION — block tails are positional
 * and the emit walk skips RESERVED — only stop counting as anything. */
static aclspv_wrd_t s_kill_block(
		aclcur_t*		p_buf,
		aclspv_wrd_t		c_n,
		aclcur_id_t		c_lbl) {
	aclspv_wrd_t i;
	aclspv_wrd_t c_killed = 0;

	for(i = 0; i < c_n; ++i) {
		aclcur_t* q = &p_buf[i];

		if(q->m_class == ACLCUR_RESERVED)
			continue;

		if(q->m_class == ACLCUR_LBL) {
			if(q->m_id != c_lbl)
				continue;
		}
		else if(q->m_lbl != c_lbl)
			continue;

		if(q->m_class == ACLCUR_SW) {
			aclspv_wrd_t idx = q->m_d.m_sw.m_cases_head;

			while(idx && idx < c_n) {
				aclcur_t* p_case = &p_buf[idx];

				if(p_case->m_class != ACLCUR_SW_CASE)
					break;

				p_case->m_class = ACLCUR_RESERVED;
				p_case->m_num_ref = 0;
				++c_killed;
				idx = p_case->m_d.m_sw_case.m_nxt;
			}
		}

		q->m_class = ACLCUR_RESERVED;
		q->m_num_ref = 0;
		++c_killed;
	}

	return c_killed;
}

aclspv_compile_t aclcur_ra_deadblk_run(h_aclspv_ctx_t h_ctx) {
	aclcur_stage_t	st;
	aclcur_t*	p_buf;
	aclspv_wrd_t	c_n;
	aclspv_wrd_t	c_killed = 0;
	aclcur_id_t	c_root = 0;
	aclspv_wrd_t	i;

	if(!h_ctx || !h_ctx->m_ra.m_p)
		return ACLSPV_COMPILE_OK;

	if(!h_ctx->m_cursors.m_p || !h_ctx->m_num_cursor)
		return ACLSPV_COMPILE_OK;

	if(aclcur_stage_open(&st, h_ctx))
		return h_ctx->m_err;

	p_buf	= (aclcur_t*)st.m_v.m_p;
	c_n	= st.m_n;

	for(i = 0; i < c_n; ++i) {
		if(p_buf[i].m_class == ACLCUR_LBL
				&& (p_buf[i].m_flag0 & aclcur_flag0_lbl(ACLCUR_FLAG0_LBL_ROOT))) {
			c_root = p_buf[i].m_id;
			break;
		}
	}

	unless(c_root) {
		aclcur_stage_fini(&st);
		return h_ctx->m_err;
	}

	{
		x_aclspv_vec	id_v;
		x_aclspv_vec	cnt_v;
		aclcur_id_t*	ids;
		aclspv_wrd_t*	cnt;
		aclspv_wrd_t	c_cap;
		aclspv_wrd_t	c_lbl;
		aclspv_wrd_t	c_n_orig;
		aclspv_bool_t	c_changed;

		aclmem_init(&id_v, h_ctx);
		aclmem_init(&cnt_v, h_ctx);

		/** the label table: slot 0 is the root, then every other live label.
		 * sized once; a killed label's slot is zeroed, so the table never
		 * grows. */
		c_lbl = 0;

		for(i = 0; i < c_n; ++i)
			if(p_buf[i].m_class == ACLCUR_LBL)
				++c_lbl;

		c_cap = c_lbl ? c_lbl : 1u;

		if(s_aclmem_calloc2(&id_v, c_cap, sizeof(aclcur_id_t), ACLSPV_COMPILE_ALLOC_FAILED)
				|| s_aclmem_calloc2(&cnt_v, c_cap, sizeof(aclspv_wrd_t), ACLSPV_COMPILE_ALLOC_FAILED)) {
			aclmem_fini(&id_v);
			aclmem_fini(&cnt_v);
			aclcur_stage_fini(&st);
			return h_ctx->m_err;
		}

		ids	= (aclcur_id_t*)id_v.m_p;
		cnt	= (aclspv_wrd_t*)cnt_v.m_p;

		c_lbl = 0;
		for(i = 0; i < c_n; ++i) {
			if(p_buf[i].m_class == ACLCUR_LBL) {
				ids[c_lbl++] = p_buf[i].m_id;
			}
		}

		/** the label table's cap is fixed at the labels the buffer came with:
		 * a fresh dead merge appended below is not a block the sweep judges. */
		c_n_orig = c_n;

		do {
			aclspv_wrd_t k;

			c_changed = 0;

			/** count the incoming edges of each LIVE label over the nodes
			 * that still exist: a killed block's nodes are RESERVED, so
			 * their edges are already gone. */
			for(k = 0; k < c_cap; ++k)
				cnt[k] = 0;

			for(i = 0; i < c_n_orig; ++i) {
				aclcur_id_t	T[ACLCUR_DEADBLK_MAX_EDGE_PER_NODE];
				aclspv_wrd_t	nt;
				aclspv_wrd_t	t;

				if(p_buf[i].m_class == ACLCUR_RESERVED)
					continue;

				nt = s_arms_of(&p_buf[i], T,
						ACLCUR_DEADBLK_MAX_EDGE_PER_NODE);

				for(t = 0; t < nt; ++t) {
					/** an edge into a live non-root label of this buffer
					 * keeps it alive. one into the root, or into a label
					 * that is not a block of this buffer (or already died),
					 * says nothing about any killable block. */
					if(!s_edge_counts(ids, c_cap, T[t]))
						continue;

					for(k = 0; k < c_cap; ++k) {
						if(ids[k] == T[t]) {
							if(ids[k] != c_root)
								++cnt[k];
							break;
						}
					}
				}
			}

			for(k = 0; k < c_cap; ++k) {
				if(!ids[k] || ids[k] == c_root)
					continue;

				if(cnt[k] != 0u)
					continue;

				/** a selection header that named it redraws its merge to
				 * a fresh dead block (one per header), then the block is
				 * tombstoned. the insert below may move the buffer and
				 * shift the tail, so re-find the tail label each round. */
				{
					aclspv_wrd_t i_tail = ACLCUR_IDX_INVAL;

					for(i = st.m_n; i --> 0; ) {
						if(((aclcur_t*)st.m_v.m_p)[i].m_class == ACLCUR_LBL) {
							i_tail = i;
							break;
						}
					}

					if(i_tail != ACLCUR_IDX_INVAL)
						s_unname(&st, i_tail, ids[k],
								c_root, h_ctx);
				}
				p_buf = (aclcur_t*)st.m_v.m_p;

				c_killed += s_kill_block(p_buf, c_n, ids[k]);
				ids[k] = 0;
				c_changed = 1;
			}
		} while(c_changed);

		aclmem_fini(&id_v);
		aclmem_fini(&cnt_v);
	}

	if(c_killed) {
		/** the root label's open-block cursor is positional: re-point it at
		 * the last label that is still live (see aclcur_stage_publish). */
		aclspv_wrd_t c_last = ACLCUR_IDX_INVAL;

		for(i = 0; i < c_n; ++i) {
			if(p_buf[i].m_class == ACLCUR_LBL
					&& i != 0u)
				c_last = i;
		}

		for(i = 0; i < c_n; ++i) {
			if(p_buf[i].m_class == ACLCUR_LBL
					&& (p_buf[i].m_flag0
						& aclcur_flag0_lbl(ACLCUR_FLAG0_LBL_ROOT))) {
				p_buf[i].m_d.m_lbl.m_idx_cur = c_last != ACLCUR_IDX_INVAL
					? c_last : i;
				break;
			}
		}

		/** the predecessor-cache slot index rides on the label node, and a
		 * staged copy keeps the old physical index (the buffer is not
		 * compacted). a label the previous passes solved may carry a slot
		 * that the swap below resets along with its cache — the stale
		 * index would then name a slot the fresh cache does not have.
		 * clear it here, before signalling that derived indexes are stale. */
		for(i = 0; i < c_n; ++i) {
			if(p_buf[i].m_class == ACLCUR_LBL)
				p_buf[i].m_d.m_lbl.m_pred_slot = ACLCUR_IDX_INVAL;
		}

		/** the same goes for the predecessor cache this pass's OWN liveness
		 * bundle may have built over the old buffer: the swap drops it, and
		 * a label's cached slot must not outlive it. */
		h_ctx->m_ssa_pred_cache.m_num	= 0;
		h_ctx->m_ssa_pred_blk.m_sz	= 0;
		h_ctx->m_ssa_pred_cap		= 0;
		h_ctx->m_ssa_branch.m_num	= 0;
		h_ctx->m_ssa_branch.m_idx.m_sz	= 0;
		h_ctx->m_ssa_live.m_sz		= 0;
		h_ctx->m_ssa_live_num		= 0;
		h_ctx->m_ssa_preds_num		= 0;

		if(aclcur_stage_publish(&st, h_ctx)) {
			aclcur_stage_fini(&st);
			return h_ctx->m_err;
		}

	}

	if(h_ctx->m_usrcfg.m_flag0 & ACLSPV_CTX_FLAG0_DUMP_DIAGNOSTICS)
		fprintf(stderr, "[deadblk] killed %lu node(s)\n"
				, (unsigned long)c_killed);

	aclcur_stage_fini(&st);
	return h_ctx->m_err;
}

#else /* !__ACLSPV_RA_DEADBLK */

/** the sweep is compiled out: the pass is not in the RA table either (see
 * ./ra.c), and this entry stays for a caller that links against the symbol. */
aclspv_compile_t	aclcur_ra_deadblk_run(h_aclspv_ctx_t h_ctx) {
	(void)h_ctx;
	return ACLSPV_COMPILE_OK;
}

#endif /* __ACLSPV_RA_DEADBLK */
