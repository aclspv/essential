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

#include "./lbl.h"
#include <aclctx/err.h>
#include "./util.h"
#include "./reg.h"
#include "./idmap.h"

#include <aclmem.h>

#include <util/log.h>

ae2f_ccpure aclcur_lblid_t aclcur_get_lbl_last(h_aclspv_ctx_t h_ctx) {
	h_aclcur_t r = aclcur_get_lbl_last1(h_ctx);
	return r ? r->m_id : 0;
}


ae2f_ccpure struct aclcur* aclcur_get_lbl_last1(h_aclspv_ctx_t h_ctx) {
	aclspv_wrd_t i;
	const aclspv_wrd_t c = h_ctx->m_num_cursor;

	for(i = 0; i < c; ++i) {
		h_aclcur_t p = &s_get_buf(h_ctx)[i];
		if(p->m_class == ACLCUR_LBL)
			break;
	}

	while(i < c) {
		h_aclcur_t p = &s_get_buf(h_ctx)[i];
		aclspv_wrd_t i_new = i + p->m_d.m_lbl.m_nop;

		ae2f_ifnezerr_strict(i_new <= i) {
			_aclctx_err(h_ctx, ACLSPV_COMPILE_IDX_OVERFLOW);
			return 0;
		}

		if(i_new == c)
			return p;

		if(i_new > c)
			return 0;

		ae2f_ifnezerr_strict(s_get_buf(h_ctx)[i_new].m_class != ACLCUR_LBL) {
			return p;
		}

		i = i_new;
	}

	return 0;
}

static aclcur_t* s_get_root1(h_aclspv_ctx_t h_ctx) {
	h_aclcur_t p = aclcur_get_node_idx(ACLCUR_IDX_ROOT, h_ctx);
	return (p && p->m_class == ACLCUR_LBL) ? p : 0;
}

static const aclcur_t* s_get_root1_c(const x_aclspv_ctx* ae2f_restrict h_ctx) {
	const aclcur_t* p = aclcur_get_node_idx(ACLCUR_IDX_ROOT, h_ctx);
	return (p && p->m_class == ACLCUR_LBL) ? p : 0;
}

ae2f_ccpure aclcur_idx_t aclcur_get_idx_lbl_cur(const x_aclspv_ctx* ae2f_restrict h_ctx) {
	const aclcur_t* p_root = s_get_root1_c(h_ctx);

	return p_root ? p_root->m_d.m_lbl.m_idx_cur : ACLCUR_IDX_INVAL;
}

ae2f_ccpure aclcur_t* aclcur_get_lbl_cur1(h_aclspv_ctx_t h_ctx) {
	return aclcur_get_node_idx(aclcur_get_idx_lbl_cur(h_ctx), h_ctx);
}

ae2f_ccpure aclcur_lblid_t aclcur_get_lbl_cur(h_aclspv_ctx_t h_ctx) {
	h_aclcur_t p = aclcur_get_lbl_cur1(h_ctx);
	return p ? p->m_id : 0;
}

static void s_set_lbl_fnterm(aclspv_bool_t c_on, h_aclspv_ctx_t h_ctx);

aclspv_bool_t aclcur_lbl_is_fnterm(h_aclspv_ctx_t h_ctx) {
	h_aclcur_t p_root = s_get_root1(h_ctx);

	ae2f_ifezerr(p_root)
		return 0;

	return (aclspv_bool_t)(p_root->m_flag0
			& aclcur_flag0(ACLCUR_FLAG0_LBLTERM));
}

static void s_set_lbl_fnterm(aclspv_bool_t c_on, h_aclspv_ctx_t h_ctx) {
	h_aclcur_t p_root = s_get_root1(h_ctx);

	ae2f_ifezerr(p_root)
		return;

	if(c_on)
		p_root->m_flag0 |= aclcur_flag0(ACLCUR_FLAG0_LBLTERM);
	else
		p_root->m_flag0 &= (aclspv_wrd_t)~aclcur_flag0(
				ACLCUR_FLAG0_LBLTERM);
}

void aclcur_set_lbl_fnterm(aclspv_bool_t c_on, h_aclspv_ctx_t h_ctx) {
	s_set_lbl_fnterm(c_on, h_ctx);
}

aclspv_bool_t aclcur_lbl_cur_is_open(h_aclspv_ctx_t h_ctx) {
	h_aclcur_t p_lbl = aclcur_get_lbl_cur1(h_ctx);

	ae2f_ifezerr(p_lbl)
		return 0;

	/** a label nobody branches to is powered off at emission: its
	 * instructions never land, so nothing is left open to terminate. */
	unless(p_lbl->m_num_ref)
		return 0;

	if(p_lbl->m_d.m_lbl.m_nop < 2u)
		return 1;

	/** a block whose tail is a terminator is closed; one whose tail is
	 * anything else still falls through. the terminator classification is
	 * aclcur_term's, so a new terminator is seen here without a switch. */
	return (aclspv_bool_t)!aclcur_lbl_terminated(p_lbl);
}

/** the root label owns the open-label cursor. */
static void s_set_idx_lbl_cur(aclcur_idx_t c_idx, h_aclspv_ctx_t h_ctx) {
	h_aclcur_t p_root = s_get_root1(h_ctx);

	if(p_root)
		p_root->m_d.m_lbl.m_idx_cur = c_idx;
}

ae2f_ccpure aclspv_bool_t aclcur_get_fnret(const x_aclspv_ctx* ae2f_restrict h_ctx) {
	const aclcur_t* p_root = s_get_root1_c(h_ctx);
	return p_root ? p_root->m_d.m_lbl.m_fnret : 0;
}

void aclcur_set_fnret(aclspv_bool_t c_ret, h_aclspv_ctx_t h_ctx) {
	h_aclcur_t p_root = s_get_root1(h_ctx);

	if(p_root)
		p_root->m_d.m_lbl.m_fnret = c_ret;
}

ae2f_ccpure aclcur_lblid_t aclcur_get_break_loop(const x_aclspv_ctx* ae2f_restrict h_ctx) {
	const aclcur_t* p_root = s_get_root1_c(h_ctx);
	return p_root ? p_root->m_d.m_lbl.m_break_loop : 0;
}

ae2f_ccpure aclcur_lblid_t aclcur_get_continue_loop(const x_aclspv_ctx* ae2f_restrict h_ctx) {
	const aclcur_t* p_root = s_get_root1_c(h_ctx);
	return p_root ? p_root->m_d.m_lbl.m_continue_loop : 0;
}

void aclcur_set_break_loop(aclcur_lblid_t c_lbl, h_aclspv_ctx_t h_ctx) {
	h_aclcur_t p_root = s_get_root1(h_ctx);

	if(p_root)
		p_root->m_d.m_lbl.m_break_loop = c_lbl;
}

void aclcur_set_continue_loop(aclcur_lblid_t c_lbl, h_aclspv_ctx_t h_ctx) {
	h_aclcur_t p_root = s_get_root1(h_ctx);

	if(p_root)
		p_root->m_d.m_lbl.m_continue_loop = c_lbl;
}

ae2f_ccpure aclty_id_t aclcur_get_retty(const x_aclspv_ctx* ae2f_restrict h_ctx) {
	const aclcur_t* p;

	ae2f_ifezerr(h_ctx)			return ACLSPV_ID_VOID;
	ae2f_ifezerr(h_ctx->m_num_cursor)	return ACLSPV_ID_VOID;

	/** the root label is node 0: see aclcur_cfg_root. */
	p = s_get_buf_c(h_ctx);
	ae2f_ifnezerr_strict(p->m_class != ACLCUR_LBL)	return ACLSPV_ID_VOID;

	return p->m_ty ? p->m_ty : ACLSPV_ID_VOID;
}

/** count every J / JC edge targeting the new label across the whole
 * buffer, including edges from blocks that are dead themselves: the
 * power-off sweep (lbl/emit.c) decrements the target of every edge it
 * elides, so each edge must be counted exactly once at creation for the
 * live/dead accounting to balance. */
/** count the incoming edges to c_lbl, and report the FIRST branch (in cursor
 * order) that names it — which is the block c_lbl sits in lexically.
 *
 * one scan serves both because the block-extent bookkeeping already needs the
 * edge count, and the parent is the block the first naming branch belongs to.
 * aclcur_opdedup_* used to rediscover it per op with a full scan of its own,
 * which made a long straight-line body quadratic. */
static aclspv_wrd_t s_fndjmp_count(
		aclcur_lblid_t		c_lbl,
		aclspv_wrd_t* ae2f_restrict	wr_parent,
		h_aclspv_ctx_t		h_ctx
		) {
	aclspv_wrd_t c_num_ref = 0;
	aclspv_wrd_t i;

	unless(wr_parent)
		return 0;

	*wr_parent = 0;

	for(i = 0; i < h_ctx->m_num_cursor; ++i) {
		h_aclcur_t p_edge = &s_get_buf(h_ctx)[i];
		aclspv_bool_t c_hit = 0;

		switch(p_edge->m_class) {
			case ACLCUR_J:
				if(p_edge->m_d.m_j.m_lbl == c_lbl) { ++c_num_ref; c_hit = 1; }
				break;

			case ACLCUR_JC:
				if(p_edge->m_d.m_jc.m_lbl_false == c_lbl) { ++c_num_ref; c_hit = 1; }
				if(p_edge->m_d.m_jc.m_lbl_true == c_lbl) { ++c_num_ref; c_hit = 1; }
				if(p_edge->m_d.m_jc.m_merge == c_lbl) { ++c_num_ref; c_hit = 1; }
				if(p_edge->m_d.m_jc.m_continue == c_lbl) { ++c_num_ref; c_hit = 1; }
				break;

			case ACLCUR_SW: {
				aclspv_wrd_t idx = p_edge->m_d.m_sw.m_cases_head;

				if(p_edge->m_d.m_sw.m_default == c_lbl) { ++c_num_ref; c_hit = 1; }
				if(p_edge->m_d.m_sw.m_merge == c_lbl) { ++c_num_ref; c_hit = 1; }

				while(idx) {
					h_aclcur_t p_case = aclcur_get_node_idx(idx, h_ctx);

					if(!p_case || p_case->m_class != ACLCUR_SW_CASE)
						break;
					if(p_case->m_d.m_sw_case.m_lbl == c_lbl) {
						++c_num_ref;
						c_hit = 1;
					}
					idx = p_case->m_d.m_sw_case.m_nxt;
				}
				break;
			}

			default:
				break;
		}

		/** the FIRST naming branch decides the parent: the branch precedes
		 * the block it names, and a later one is a back edge. */
		if(c_hit && !*wr_parent && p_edge->m_lbl && p_edge->m_lbl != c_lbl)
			*wr_parent = p_edge->m_lbl;
	}

	return c_num_ref;
}

aclcur_lblid_t aclcur_cfg_lbl(aclcur_lblid_t c, h_aclspv_ctx_t h_ctx) {
	aclspv_id_t p_lbl		= aclcur_cfg_node(c, h_ctx);
	h_aclcur_t p		= aclcur_get_node(p_lbl, h_ctx);
	h_aclcur_t lbl_prv;
	aclspv_id_t PARENT		= 0;
	aclspv_wrd_t DEPTH		= 0;

	ae2f_ifezerr(p)		return 0;
	ae2f_ifezerr(p_lbl)	return 0;

	p->m_class		= ACLCUR_LBL;
	p->m_d.m_lbl.m_nop	= 1;
	p->m_d.m_lbl.m_pred_slot	= ACLCUR_IDX_INVAL;

	/** a new block starts here: an earlier inlined slice's "no
	 * fall-through" does not describe it. */
	s_set_lbl_fnterm(0, h_ctx);


	/** 
	 * root is not bootstrapped by this.
	 * therefore, previous label is guaranteed.
	 * root of the previous label is propagated to this.
	 * */
	ae2f_ifezerr(lbl_prv = aclcur_get_node(p->m_lbl, h_ctx))
		return 0;
	p->m_d.m_lbl.m_root = lbl_prv->m_d.m_lbl.m_root;

	/** count the incoming edges to the new label, and stamp its lexical
	 * parent — one scan, used by every later dominance query instead of one
	 * scan per query. */
	p->m_num_ref += s_fndjmp_count(p_lbl, &PARENT, h_ctx);

	/** STAMP THE LEXICAL PARENT AND DEPTH. the naming branch is in the buffer
	 * now, so this is the once-and-only time the answer is both available and
	 * cheap: the scan above already found the first branch naming this block.
	 * the depth is its parent's depth plus one, which is why a block can only
	 * be stamped after the block that branches to it. */
	if(PARENT) {
		const h_aclcur_t p_par = aclcur_get_node(PARENT, h_ctx);

		if(p_par && p_par->m_class == ACLCUR_LBL) {
			DEPTH = p_par->m_d.m_lbl.m_depth + 1u;

			if(!p_par->m_d.m_lbl.m_parent_ready) {
				/** the parent's own parent is unknown: fall back to 0 rather
				 * than invent a depth. the accessor recomputes in that case. */
				DEPTH = 0;
			}
		}
		else
			PARENT = 0;
	}

	ae2f_ifezerr(p = aclcur_get_node(p_lbl, h_ctx))
		return 0;

	p->m_d.m_lbl.m_parent		= PARENT;
	p->m_d.m_lbl.m_depth		= DEPTH;
	p->m_d.m_lbl.m_parent_ready	= 1;

	--lbl_prv->m_d.m_lbl.m_nop;

	/** this is now the open block: the cached label index is O(1) and
	 * survives buffer realloc (it is an index, not a pointer). */
	s_set_idx_lbl_cur((aclcur_idx_t)(p - s_get_buf(h_ctx)), h_ctx);

	/** NO dedup reset here. it used to drop the scratch on every label open,
	 * which capped reuse at one block. cross-block reuse is legal exactly when
	 * the producer DOMINATES the use, and each record carries the block it was
	 * minted in plus that block's depth, so aclcur_opdedup_find can decide that
	 * per candidate. the table therefore outlives the block. */

	/** a new block starts here: nothing of the register value cache carries
	 * over. a value tracked in a previous block must not be reused inside
	 * this one (a load emitted in a block that does not dominate this one
	 * would be referenced -> dominance violation). untrack() clears the
	 * TRACKED flag together with m_val/m_val_mask/m_val_lit, preserving the
	 * invariant load.c relies on: TRACKED clear ==> m_val == 0. */
	{
		aclspv_wrd_t i;
		for(i = h_ctx->m_num_cursor; i --> 0; ) {
			h_aclcur_t p2 = &s_get_buf(h_ctx)[i];
			if(p2->m_class == ACLCUR_REG)
				aclcur_reg_untrack(p2->m_id, h_ctx);
		}
	}

	return p->m_lbl = p->m_id;
}

/** mark a label as the loop header (the while-cond block).
 * only the header takes the marker: the back edge is not carved yet
 * when its loads resolve, so no graph shape reveals the loopness then.
 * everything else (the body, the store-side and phi-side decisions)
 * is derived from graph structure: the loop JC's continue target at
 * carve time, and emit-time cycle membership. */
aclcur_lblid_t aclcur_cfg_lbl_loop(aclcur_lblid_t c_lbl, h_aclspv_ctx_t h_ctx) {
	h_aclcur_t p = aclcur_get_node(c_lbl, h_ctx);

	ae2f_ifezerr(p)		return 0;
	if(p->m_class != ACLCUR_LBL)
		return 0;

	p->m_flag0 |= aclcur_flag0_lbl(ACLCUR_FLAG0_LBL_LOOP);
	return c_lbl;
}

aclcur_lblid_t aclcur_cfg_root(aclty_id_t c_retty, h_aclspv_ctx_t h_ctx) {
	h_aclcur_t p;

	ae2f_ifezerr(h_ctx)
		return 0;

	/** the root must occupy node 0: see struct aclcur::m_ty. */
	ae2f_ifnezerr_strict(h_ctx->m_num_cursor)
		return 0;

	/** a new function scope starts: stale id -> index entries belong to the
	 * previous function and must not shadow this one. */
	aclcur_idmap_clear(h_ctx);
	h_ctx->m_ssa_branch.m_num	= 0;
	h_ctx->m_ssa_branch.m_idx.m_sz	= 0;
	h_ctx->m_ssa_pred_cache.m_num		= 0;
	h_ctx->m_ssa_pred_cache.m_slot.m_sz	= 0;
	h_ctx->m_ssa_pred_blk.m_sz		= 0;
	h_ctx->m_ssa_pred_cap			= 0;
	h_ctx->m_ssa_live.m_sz			= 0;
	h_ctx->m_ssa_live_num			= 0;
	h_ctx->m_ssa_mslot.m_sz			= 0;
	h_ctx->m_ssa_mslot_cap			= 0;
	h_ctx->m_ssa_cov.m_sz			= 0;
	h_ctx->m_ssa_preds.m_sz			= 0;
	h_ctx->m_ssa_preds_cap			= 0;
	h_ctx->m_ssa_preds_num			= 0;
	h_ctx->m_ssa_phi.m_num			= 0;
	h_ctx->m_ssa_phi.m_slot.m_sz		= 0;
	h_ctx->m_ssa_entry.m_num		= 0;
	h_ctx->m_ssa_entry.m_cap		= 0;
	h_ctx->m_ssa_entry.m_slot.m_sz		= 0;
	h_ctx->m_ssa_visit.m_sz			= 0;
	h_ctx->m_ssa_visit_num			= 0;
	h_ctx->m_opdedup.m_sz			= 0;
	h_ctx->m_opdedup_num			= 0;
	h_ctx->m_ssa_qgen			= 0;

	/** replicate the append of aclcur_cfg_node2, minus the label requirement. */
	ae2f_ifnezerr(s_aclmem_cgrow2(
				&h_ctx->m_cursors
				, 1
				, sizeof(aclcur_t)
				, ACLSPV_COMPILE_ALLOC_FAILED))
		return 0;
	h_ctx->m_num_cursor = 1;

	/** the buffer must be live from here on. */
	ae2f_ifezerr(s_get_buf(h_ctx))
		return 0;

	p = &s_get_buf(h_ctx)[0];
	aclmemzero(p, sizeof(*p));

	p->m_class		= ACLCUR_LBL;
	p->m_flag0		= aclcur_flag0_lbl(ACLCUR_FLAG0_LBL_ROOT);
	p->m_id			= h_ctx->m_id_rsvd++;

	if(aclcur_idmap_put(h_ctx, p->m_id, ACLCUR_IDX_ROOT)) {
		_aclctx_err(h_ctx, ACLSPV_COMPILE_ALLOC_FAILED);
		return 0;
	}
	p->m_d.m_lbl.m_nop	= 1;
	p->m_d.m_lbl.m_root	= p->m_id;
	p->m_lbl		= p->m_id;
	p->m_ty			= c_retty;
	p->m_num_ref		= 1;

	/** the root is the first open block and the function-level state home. */
	p->m_d.m_lbl.m_idx_cur		= ACLCUR_IDX_ROOT;
	p->m_d.m_lbl.m_fnret		= 0;
	p->m_d.m_lbl.m_break_loop	= 0;
	p->m_d.m_lbl.m_continue_loop	= 0;
	p->m_d.m_lbl.m_pred_slot	= ACLCUR_IDX_INVAL;

	return p->m_id;
}
