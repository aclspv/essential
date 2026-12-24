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

#include "./term.h"

#include <aclctx/err.h>
#include <acldiag/loc.h>

#include <aclcur/common.h>
#include <aclcur/term.h>
#include <aclcur/util.h>

#include <aclmem.h>

/** block index of label id `c_lbl`, or `ACLCUR_IDX_INVAL`. the analysis keeps
 * the blocks' CURSOR indices in `m_term.m_idx`, in cursor order; the label id
 * is the node's `m_id`. a linear scan (functions are small; the dominance
 * analysis does the same). */
static aclspv_wrd_t s_blk_of(const x_aclspv_ctx* ae2f_restrict h_ctx, aclcur_lblid_t c_lbl) {
	const aclspv_wrd_t* p_lbl;
	aclspv_wrd_t n;
	aclspv_wrd_t i;

	p_lbl = h_ctx->m_term.m_idx.m_p;
	n = h_ctx->m_term.m_num_blk;

	if(!p_lbl)
		return ACLCUR_IDX_INVAL;

	for(i = 0; i < n; ++i) {
		const aclspv_wrd_t c_ci = p_lbl[i];

		if(c_ci < h_ctx->m_num_cursor
				&& s_get_buf_c(h_ctx)[c_ci].m_id == c_lbl)
			return i;
	}

	return ACLCUR_IDX_INVAL;
}

/** push one target label id: look the block up and, when it is not reached
 * yet, mark it and add it to the worklist. */
static void s_reach_label(
		aclcur_lblid_t		c_lbl,
		aclspv_wrd_t		wr_stack[],
		aclspv_wrd_t* ae2f_restrict	rw_n,
		h_aclspv_ctx_t		h_ctx
		) {
	aclspv_wrd_t* ae2f_restrict p_flags;
	aclspv_wrd_t	b;

	if(!c_lbl)
		return;

	b = s_blk_of(h_ctx, c_lbl);

	if(b == ACLCUR_IDX_INVAL)
		return;

	p_flags = (aclspv_wrd_t*)h_ctx->m_term.m_blk.m_p;

	if(p_flags[b] & (aclspv_wrd_t)ACLCUR_TERM_BLK_REACHABLE)
		return;

	p_flags[b] |= (aclspv_wrd_t)ACLCUR_TERM_BLK_REACHABLE;

	if(*rw_n < h_ctx->m_term.m_num_blk)
		wr_stack[(*rw_n)++] = b;
}

void	aclcur_term_free(h_aclspv_ctx_t h_ctx) {
	ae2f_ifezerr(h_ctx)
		return;

	aclmem_fini(&h_ctx->m_term.m_blk);
	aclmem_fini(&h_ctx->m_term.m_idx);
	aclmem_fini(&h_ctx->m_term.m_work);

	h_ctx->m_term.m_num_blk		= 0;
	h_ctx->m_term.m_from_cursor	= 0;
	h_ctx->m_term.m_built		= 0;
	h_ctx->m_term.m_bad		= 0;
	h_ctx->m_term.m_tail_terminated	= 0;
	h_ctx->m_term.m_num_after_term	= 0;
	h_ctx->m_term.m_first_after_term_idx = ACLCUR_IDX_INVAL;
}

aclspv_bool_t	aclcur_term_ready(const x_aclspv_ctx* ae2f_restrict h_ctx) {
	ae2f_ifezerr(h_ctx)
		return 0;

	unless(h_ctx->m_term.m_built)
		return 0;

	unless(!h_ctx->m_term.m_bad)
		return 0;

	return (aclspv_bool_t)(h_ctx->m_term.m_from_cursor == h_ctx->m_num_cursor);
}

aclspv_compile_t	aclcur_term_build(h_aclspv_ctx_t h_ctx) {
	const aclcur_t*		buf;
	aclspv_wrd_t		c_n = 0;
	aclspv_wrd_t		i;
	aclspv_wrd_t*		p_idx;
	aclspv_wrd_t*		p_flags;
	aclspv_wrd_t*		p_stack;
	aclspv_wrd_t		n_stack;
	aclspv_wrd_t		b_first_reach;
	aclspv_wrd_t		b_last_reach;
	aclspv_wrd_t		b_prev_term;

	ae2f_ifezerr(h_ctx)
		return ACLSPV_COMPILE_PRM_INVAL_NIL;

	if(aclcur_term_ready(h_ctx))
		return ACLSPV_COMPILE_OK;

	aclcur_term_free(h_ctx);

	buf = s_get_buf_c(h_ctx);

	for(i = 0; i < h_ctx->m_num_cursor; ++i)
		if(buf[i].m_class == ACLCUR_LBL)
			++c_n;

	unless(c_n) {
		h_ctx->m_term.m_from_cursor	= h_ctx->m_num_cursor;
		h_ctx->m_term.m_built		= 1;
		h_ctx->m_term.m_bad		= 0;
		h_ctx->m_term.m_tail_terminated	= 0;

		return ACLSPV_COMPILE_OK;
	}

	h_ctx->m_term.m_bad = 1;

	aclmem_init(&h_ctx->m_term.m_blk, h_ctx);
	aclmem_init(&h_ctx->m_term.m_idx, h_ctx);
	aclmem_init(&h_ctx->m_term.m_work, h_ctx);

	if(s_aclmem_cgrow2(&h_ctx->m_term.m_blk, c_n, sizeof(aclspv_wrd_t)
				, ACLSPV_COMPILE_ALLOC_FAILED)
			|| s_aclmem_cgrow2(&h_ctx->m_term.m_idx, c_n, sizeof(aclspv_wrd_t)
				, ACLSPV_COMPILE_ALLOC_FAILED))
		return h_ctx->m_err;

	p_idx = (aclspv_wrd_t*)h_ctx->m_term.m_idx.m_p;
	p_flags = (aclspv_wrd_t*)h_ctx->m_term.m_blk.m_p;

	{
		aclspv_wrd_t k = 0;

		/** pass 1: collect the blocks in cursor order and classify each
		 * block's tail through aclcur_term. */
		for(i = 0; i < h_ctx->m_num_cursor; ++i) {
			if(buf[i].m_class != ACLCUR_LBL)
				continue;

			p_idx[k] = i;
			p_flags[k] = 0;

			if(aclcur_lbl_terminated(&buf[i]))
				p_flags[k] |= (aclspv_wrd_t)ACLCUR_TERM_BLK_TERMINATED;

			++k;
		}

		h_ctx->m_term.m_num_blk = k;
	}

	/** the worklist for the reachability walk: one slot per block. */
	if(s_aclmem_cgrow2(&h_ctx->m_term.m_work, c_n, sizeof(aclspv_wrd_t)
				, ACLSPV_COMPILE_ALLOC_FAILED))
		return h_ctx->m_err;

	p_stack = (aclspv_wrd_t*)h_ctx->m_term.m_work.m_p;

	/** the root label is the block the function's entry belongs to: the
	 * label carrying ACLCUR_FLAG0_LBL_ROOT. */
	b_first_reach = ACLCUR_IDX_INVAL;

	for(i = 0; i < h_ctx->m_term.m_num_blk; ++i) {
		const aclcur_t* p_lbl = &buf[p_idx[i]];

		if(p_lbl->m_flag0 & aclcur_flag0_lbl(ACLCUR_FLAG0_LBL_ROOT)) {
			b_first_reach = i;
			break;
		}
	}

	/** no root flag: fall back to the first block, which is what
	 * aclcur_cfg_root makes of node 0. */
	if(b_first_reach == ACLCUR_IDX_INVAL)
		b_first_reach = 0;

	/* pass 2: BFS from the root over the block edges (the same edge set the
	 * dominance and liveness walks use: a J target, any JC target, any SW
	 * target — a terminator with no target ends the path; a non-terminated
	 * block has no edge here either). */
	n_stack = 0;

	p_flags[b_first_reach] |= (aclspv_wrd_t)ACLCUR_TERM_BLK_REACHABLE;
	p_stack[n_stack++] = b_first_reach;

	while(n_stack) {
		const aclspv_wrd_t c_blk = p_stack[--n_stack];
		const aclspv_wrd_t c_ci = p_idx[c_blk];
		const aclcur_t* p_lbl = &buf[c_ci];
		const aclcur_t* p_tail = aclcur_lbl_tail1_c(p_lbl);

		unless(p_tail)
			continue;

		switch(aclcur_term_of(p_tail)) {
			case ACLCUR_TERM_J:
				s_reach_label(p_tail->m_d.m_j.m_lbl, p_stack, &n_stack, h_ctx);
				break;

			case ACLCUR_TERM_JC:
				s_reach_label(p_tail->m_d.m_jc.m_lbl_true, p_stack, &n_stack, h_ctx);
				s_reach_label(p_tail->m_d.m_jc.m_lbl_false, p_stack, &n_stack, h_ctx);
				s_reach_label(p_tail->m_d.m_jc.m_merge, p_stack, &n_stack, h_ctx);
				s_reach_label(p_tail->m_d.m_jc.m_continue, p_stack, &n_stack, h_ctx);
				break;

			case ACLCUR_TERM_SW: {
				aclspv_wrd_t ci = p_tail->m_d.m_sw.m_cases_head;

				s_reach_label(p_tail->m_d.m_sw.m_default, p_stack, &n_stack, h_ctx);
				s_reach_label(p_tail->m_d.m_sw.m_merge, p_stack, &n_stack, h_ctx);

				while(ci) {
					const aclcur_t* pc = aclcur_get_node_idx(ci, h_ctx);

					if(!pc || pc->m_class != ACLCUR_SW_CASE)
						break;

					s_reach_label(pc->m_d.m_sw_case.m_lbl, p_stack, &n_stack, h_ctx);
					ci = pc->m_d.m_sw_case.m_nxt;
				}
				break;
			}

			case ACLCUR_TERM_RET:
			case ACLCUR_TERM_UNREACHABLE:
			case ACLCUR_TERM_EMIT:
			case ACLCUR_TERM_RAY_IGNORE:
			case ACLCUR_TERM_RAY_TERMINATE:
			default:
				/* ends the path (or a fall-through: no edge). */
				break;
		}
	}

	/* pass 3: which block the emitter writes LAST, and whether it needs a
	 * fall-off terminator. a reachable block is written; the one with the
	 * greatest cursor index is the last. */
	b_last_reach = ACLCUR_IDX_INVAL;

	for(i = 0; i < h_ctx->m_term.m_num_blk; ++i) {
		if(p_flags[i] & (aclspv_wrd_t)ACLCUR_TERM_BLK_REACHABLE)
			b_last_reach = i;
	}

	if(b_last_reach != ACLCUR_IDX_INVAL) {
		h_ctx->m_term.m_tail_terminated = (aclspv_bool_t)(
				(p_flags[b_last_reach]
				 & (aclspv_wrd_t)ACLCUR_TERM_BLK_TERMINATED) != 0);
	}
	else {
		/* no block is reachable: this is an empty graph and the function
		 * still needs its fall-off terminator. */
		h_ctx->m_term.m_tail_terminated = 0;
	}

	/* pass 4: code after a terminator statement: a non-empty block that is
	 * unreachable and whose physically previous block is terminated. */
	b_prev_term = 0;

	{
		aclspv_wrd_t n_after = 0;

		h_ctx->m_term.m_first_after_term_idx = ACLCUR_IDX_INVAL;

		for(i = 0; i < h_ctx->m_term.m_num_blk; ++i) {
			const aclcur_t* p_lbl = &buf[p_idx[i]];
			const aclspv_bool_t c_empty = (aclspv_bool_t)(
					p_lbl->m_d.m_lbl.m_nop < 2u);

			if(!c_empty
					&& !(p_flags[i] & (aclspv_wrd_t)ACLCUR_TERM_BLK_REACHABLE)
					&& b_prev_term) {
				p_flags[i] |= (aclspv_wrd_t)ACLCUR_TERM_BLK_AFTER_TERM;
				++n_after;

				if(h_ctx->m_term.m_first_after_term_idx == ACLCUR_IDX_INVAL)
					h_ctx->m_term.m_first_after_term_idx = p_idx[i];
			}

			b_prev_term = (p_flags[i]
					& (aclspv_wrd_t)ACLCUR_TERM_BLK_TERMINATED) != 0;
		}

		h_ctx->m_term.m_num_after_term = n_after;
	}

	h_ctx->m_term.m_from_cursor	= h_ctx->m_num_cursor;
	h_ctx->m_term.m_built		= 1;
	h_ctx->m_term.m_bad		= 0;

	return ACLSPV_COMPILE_OK;
}

aclspv_compile_t	aclcur_term_pass(h_aclspv_ctx_t h_ctx) {
	aclspv_compile_t e;

	ae2f_ifezerr(h_ctx)
		return ACLSPV_COMPILE_PRM_INVAL_NIL;

	(void)++h_ctx->m_term.m_num_run;

	e = aclcur_term_build(h_ctx);

	if(e)
		return e;

	/** with the flag set, code after a terminator is a REJECT record, not
	 * silently-ignored dead code. the cursor is the one stored on the orphan
	 * block, which the body emitter bound to the terminator statement. */
	if((h_ctx->m_usrcfg.m_flag0 & ACLSPV_CTX_FLAG0_ERROR_CODE_AFTER_TERM)
			&& h_ctx->m_term.m_num_after_term
			&& h_ctx->m_term.m_first_after_term_idx != ACLCUR_IDX_INVAL) {
		const aclcur_t* p = aclcur_get_node_idx(h_ctx->m_term.m_first_after_term_idx, h_ctx);

		acldiag_reject_cursor_point(h_ctx
				, p ? p->m_cur : clang_getNullCursor()
				, ACLSPV_DIAG_CODE_CODE_AFTER_TERM
				, "code after a terminator statement is unreachable"
				, (aclspv_wrd_t)(sizeof(
						"code after a terminator statement is unreachable") - 1u));
	}

	return h_ctx->m_err;
}

aclspv_wrd_t	aclcur_term_blk(const x_aclspv_ctx* ae2f_restrict h_ctx, aclcur_lblid_t c_lbl) {
	aclspv_wrd_t b;

	if(!h_ctx || !aclcur_term_ready(h_ctx))
		return 0;

	b = s_blk_of(h_ctx, c_lbl);

	if(b == ACLCUR_IDX_INVAL)
		return 0;

	return ((const aclspv_wrd_t*)h_ctx->m_term.m_blk.m_p)[b];
}

aclspv_bool_t	aclcur_term_tail_needs_term(h_aclspv_ctx_t h_ctx) {
	ae2f_ifezerr(h_ctx)
		return 1;

	unless(aclcur_term_ready(h_ctx))
		(void)aclcur_term_build(h_ctx);

	return (aclspv_bool_t)!h_ctx->m_term.m_tail_terminated;
}

aclspv_wrd_t	aclcur_term_num_after_term(h_aclspv_ctx_t h_ctx) {
	ae2f_ifezerr(h_ctx)
		return 0;

	unless(aclcur_term_ready(h_ctx))
		(void)aclcur_term_build(h_ctx);

	return h_ctx->m_term.m_num_after_term;
}

aclcur_idx_t	aclcur_term_after_term_idx(h_aclspv_ctx_t h_ctx) {
	ae2f_ifezerr(h_ctx)
		return ACLCUR_IDX_INVAL;

	unless(aclcur_term_ready(h_ctx))
		(void)aclcur_term_build(h_ctx);

	return h_ctx->m_term.m_first_after_term_idx;
}
