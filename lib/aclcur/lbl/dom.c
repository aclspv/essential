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

/** @file aclcur/lbl/dom.c
 *
 * reverse post-order and immediate dominators over the carved CFG.
 *
 * the algorithm is the classic iterative one (Cooper-Harvey-Kennedy): number
 * the blocks in reverse post-order, then repeatedly set each block's idom to
 * the intersection of its predecessors' idoms until nothing moves. iterative
 * because a block count is whatever the source says and the machine stack is
 * not an acceptable bound; fast because reverse post-order is close to
 * topological, so a few rounds converge.
 *
 * INDICES INTERNALLY. the analysis works in block INDICES (0..m_num_blk-1),
 * idom included: the intersection runs in the inner loop, and resolving an id
 * to an index there would cost a hash probe per step. the public
 * aclcur_dom_blk_t exposes the idom as an ID; the conversion happens once per
 * block when the build finishes.
 *
 * MEMORY. one allocation per array, each sized exactly what it holds:
 *
 *   m_dom.m_blk   : m_num_blk x aclcur_dom_blk_t   the public result (ids)
 *   m_dom.m_cur   : m_num_blk x word               block index -> CURSOR
 *                                                  index (the block's
 *                                                  position in m_cursors,
 *                                                  so successor lookup never
 *                                                  scans)
 *   m_dom.m_work  : 6 * m_num_blk x word           rpo[], stack[], colour[],
 *                                                  idom[], stride[], mark[]
 *   m_dom.m_pred  : E x word                        every edge once, CSR form:
 *                                                  block b's predecessors at
 *                                                  m_pred[m_pred_off[b] ...]
 *   m_dom.m_pred_pnum : m_num_blk x word           predecessors per block
 *   m_dom.m_pred_off  : (m_num_blk + 1) x word     CSR offsets (off[n] = E)
 *   m_dom.m_idx   : 2 * cap x word                 id -> block index
 * */

#include "./dom.h"
#include "../common.h"
#include "../util.h"

#include <aclmem.h>
#include <string.h>
#ifdef ACLSPV_PREDDBG
#include <stdio.h>
#endif

/* ================================================================== */
/* accessors                                                          */
/* ================================================================== */

/** block index -> label id. the public record already carries it, so the id
 * lives in exactly one place. */
static aclcur_lblid_t s_id_of(aclspv_wrd_t c_blk, const x_aclspv_ctx* ae2f_restrict h_ctx) {
	if(!h_ctx->m_dom.m_blk.m_p || c_blk >= h_ctx->m_dom.m_num_blk)
		return ACLCUR_DOM_NIL;

	return ((const aclcur_dom_blk_t*)h_ctx->m_dom.m_blk.m_p)[c_blk].m_id;
}

/** block index -> its cursor-buffer index (cached: s_succ must not scan). */
static aclspv_wrd_t s_cur_of(aclspv_wrd_t c_blk, const x_aclspv_ctx* ae2f_restrict h_ctx) {
	unless(h_ctx->m_dom.m_cur.m_p && c_blk < h_ctx->m_dom.m_num_blk)
		return ACLCUR_IDX_INVAL;

	return ((const aclspv_wrd_t*)h_ctx->m_dom.m_cur.m_p)[c_blk];
}

/** id -> block index, or ACLCUR_DOM_NIL. open addressing over m_idx, whose
 * capacity is recovered from the vector's WORD count (m_sz is a count of
 * aclspv_wrd_t, not a byte count): `keys[cap]`, then `vals[cap]`. */
static aclspv_wrd_t s_blk_of(aclcur_lblid_t c_id, const x_aclspv_ctx* ae2f_restrict h_ctx) {
	const aclspv_wrd_t*	p;
	aclspv_wrd_t		c_cap;
	aclspv_wrd_t		k;
	aclspv_wrd_t		probe = 0;

	if(!c_id)
		return ACLCUR_DOM_NIL;

	c_cap = h_ctx->m_dom.m_idx_cap;

	if(!c_cap)
		return ACLCUR_DOM_NIL;

	p = (const aclspv_wrd_t*)h_ctx->m_dom.m_idx.m_p;
	k = (aclspv_wrd_t)(c_id * 2654435761u) & (c_cap - 1u);

	while(p[k]) {
		if(p[k] == c_id)
			return p[c_cap + k];

		k = (k + 1u) & (c_cap - 1u);

		if(++probe >= c_cap)
			break;
	}

	return ACLCUR_DOM_NIL;
}

/* ================================================================== */
/* CFG                                                                */
/* ================================================================== */

/** append c_id to the block-index successor list rw_out, ignoring an
 * ACLCUR_DOM_NIL target and a target already listed. returns the new count. */
static aclspv_wrd_t s_succ_add(
		aclspv_wrd_t		c_id,
		aclspv_wrd_t		wr_out[],
		aclspv_wrd_t		c_num,
		const x_aclspv_ctx* ae2f_restrict h_ctx
		) {
	const aclspv_wrd_t	c_to = s_blk_of(c_id, h_ctx);
	aclspv_wrd_t		j;

	unless(c_to != ACLCUR_DOM_NIL)
		return c_num;

	for(j = 0; j < c_num; ++j)
		if(wr_out[j] == c_to)
			return c_num;

	wr_out[c_num] = c_to;

	return c_num + 1u;
}

/** the number of successors the block carrying c_lbl has, without materialising
 * them: the terminator's target fields plus its switch case chain. */
static aclspv_wrd_t s_succ_count(
		aclspv_wrd_t				c_blk,
		const x_aclspv_ctx* ae2f_restrict	h_ctx
		) {
	const aclspv_wrd_t	c_idx = s_cur_of(c_blk, h_ctx);
	const aclcur_t*		p_tail;

	ae2f_ifnezerr(c_idx == ACLCUR_IDX_INVAL)
		return 0;

	p_tail = aclcur_lbl_tail1_c(&s_get_buf_c(h_ctx)[c_idx]);

	if(!p_tail)
		return 0;

	switch(aclcur_term_of(p_tail)) {
		case ACLCUR_TERM_J:
			return 1u;

		case ACLCUR_TERM_JC:
			return 4u;

		case ACLCUR_TERM_SW:
			/** default and merge, plus every case target. */
			return p_tail->m_d.m_sw.m_num_case + 2u;

		default:
			return 0;
	}
}

/** the successors of the block carrying c_lbl, as block indices, into wr_out
 * which the caller has sized for s_succ_count(c_blk, h_ctx) entries.
 *
 * the terminator is the last node of the block's region — the same
 * p_lbl[m_nop - 1] offset lbl/dfs.c and ra/live.c use. a terminator naming no
 * target (a return, an unreachable) has none: that is where the path ends.
 * merge / continue targets are edges too (EMIT_aclcur_jc branches to each),
 * and a target named twice is one edge. */
static aclspv_wrd_t s_succ(
		aclspv_wrd_t				c_blk,
		aclspv_wrd_t				wr_out[],
		const x_aclspv_ctx* ae2f_restrict	h_ctx
		) {
	/** cached at build time: resolving it here would scan the cursor buffer,
	 * and s_succ runs inside the dominator fixpoint. */
	const aclspv_wrd_t	c_idx = s_cur_of(c_blk, h_ctx);
	const aclcur_t*		p_tail;
	aclspv_wrd_t		n_out = 0;

	ae2f_ifnezerr(c_idx == ACLCUR_IDX_INVAL)
		return 0;

	p_tail = aclcur_lbl_tail1_c(&s_get_buf_c(h_ctx)[c_idx]);

	if(!p_tail)
		return 0;

	switch(aclcur_term_of(p_tail)) {
		case ACLCUR_TERM_J:
			n_out = s_succ_add(p_tail->m_d.m_j.m_lbl, wr_out, n_out, h_ctx);
			break;

		case ACLCUR_TERM_JC:
			n_out = s_succ_add(p_tail->m_d.m_jc.m_lbl_true, wr_out, n_out, h_ctx);
			n_out = s_succ_add(p_tail->m_d.m_jc.m_lbl_false, wr_out, n_out, h_ctx);
			n_out = s_succ_add(p_tail->m_d.m_jc.m_merge, wr_out, n_out, h_ctx);
			n_out = s_succ_add(p_tail->m_d.m_jc.m_continue, wr_out, n_out, h_ctx);
			break;

		case ACLCUR_TERM_SW: {
			aclspv_wrd_t c = p_tail->m_d.m_sw.m_cases_head;
			aclspv_wrd_t c_case = 0;

			n_out = s_succ_add(p_tail->m_d.m_sw.m_default, wr_out, n_out, h_ctx);
			n_out = s_succ_add(p_tail->m_d.m_sw.m_merge, wr_out, n_out, h_ctx);

			while(c && c_case++ < p_tail->m_d.m_sw.m_num_case) {
				const aclcur_t* p_case = aclcur_get_node_idx(c, h_ctx);

				if(!p_case || p_case->m_class != ACLCUR_SW_CASE)
					break;

				n_out = s_succ_add(p_case->m_d.m_sw_case.m_lbl, wr_out, n_out, h_ctx);
				c = p_case->m_d.m_sw_case.m_nxt;
			}
			break;
		}

		default:
			return 0;
	}

	return n_out;
}

/** does block c_a dominate block c_b? this is the idom relation read
 * backwards: every block is on its own chain, and the root is its own idom. */
static aclspv_bool_t s_dominates(
		aclspv_wrd_t				c_a,
		aclspv_wrd_t				c_b,
		const aclspv_wrd_t* ae2f_restrict	rd_idom
		) {
	aclspv_wrd_t h;

	if(c_a == c_b)
		return 1;

	for(h = c_b; h != ACLCUR_DOM_NIL && rd_idom[h] != h; )
		if((h = rd_idom[h]) == c_a)
			return 1;

	return 0;
}

/** size the predecessor table from the graph itself: count every successor
 * edge once, fill rw_pnum[b] and the CSR offsets rw_off[b] (rw_off[c_n] is the
 * total). returns 0 on allocation failure of the scratch successor list. */
static aclspv_bool_t s_pred_count(
		aclspv_wrd_t* ae2f_restrict	rw_pnum,
		aclspv_wrd_t* ae2f_restrict	rw_off,
		const aclspv_wrd_t		c_n,
		h_aclspv_ctx_t		h_ctx
		) {
	aclspv_wrd_t	p;
	aclspv_wrd_t	cap = 8u;
	aclspv_wrd_t*	p_succ = 0;
	x_aclspv_vec	v_succ;

	if(c_n) {
		aclmem_init(&v_succ, h_ctx);

		if(s_aclmem_calloc2(&v_succ, cap, sizeof(aclspv_wrd_t), ACLSPV_COMPILE_ALLOC_FAILED))
			return 1;

		p_succ = (aclspv_wrd_t*)v_succ.m_p;
	}

	memset(rw_pnum, 0, (size_t)c_n * sizeof(aclspv_wrd_t));

	for(p = 0; p < c_n; ++p) {
		aclspv_wrd_t need = s_succ_count(p, h_ctx);
		aclspv_wrd_t c_s;
		aclspv_wrd_t k;

		/** grow to twice what this block needs, so a switch with many cases
		 * does not reallocate per case. */
		if(need > cap) {
			while(cap < need)
				cap <<= 1;

			if(s_aclmem_cgrow2(&v_succ, cap, sizeof(aclspv_wrd_t), ACLSPV_COMPILE_ALLOC_FAILED)) {
				aclmem_fini(&v_succ);
				return 1;
			}

			p_succ = (aclspv_wrd_t*)v_succ.m_p;
		}

		c_s = s_succ(p, p_succ, h_ctx);

		for(k = 0; k < c_s; ++k)
			++rw_pnum[p_succ[k]];
	}

	if(c_n)
		aclmem_fini(&v_succ);

	rw_off[0] = 0;

	for(p = 0; p < c_n; ++p)
		rw_off[p + 1u] = rw_off[p] + rw_pnum[p];

	return 0;
}

/** fill wr_pred (sized rw_off[c_n]) with each block's predecessors, written
 * into its CSR range [rw_off[t], rw_off[t] + rw_pnum[t]). rw_num is left as
 * the write cursor and restored to the counts on return. returns 0 on
 * allocation failure (the table is then left with zero counts). */
static aclspv_bool_t s_pred_fill(
		aclspv_wrd_t* ae2f_restrict	rw_pred,
		aclspv_wrd_t* ae2f_restrict	rw_num,
		const aclspv_wrd_t* ae2f_restrict	rd_off,
		const aclspv_wrd_t		c_n,
		h_aclspv_ctx_t			h_ctx
		) {
	aclspv_wrd_t p;
	aclspv_wrd_t cap = 8u;
	aclspv_wrd_t* p_succ = 0;
	x_aclspv_vec	v_succ;
	aclspv_bool_t	ret = 0;

	aclmem_init(&v_succ, h_ctx);

	if(s_aclmem_calloc2(&v_succ, cap, sizeof(aclspv_wrd_t), ACLSPV_COMPILE_ALLOC_FAILED))
		return 1;

	p_succ = (aclspv_wrd_t*)v_succ.m_p;

	for(p = 0; p < c_n; ++p) {
		aclspv_wrd_t need = s_succ_count(p, h_ctx);
		aclspv_wrd_t c_s;
		aclspv_wrd_t k;

		if(need > cap) {
			while(cap < need)
				cap <<= 1;

			if(s_aclmem_cgrow2(&v_succ, cap, sizeof(aclspv_wrd_t), ACLSPV_COMPILE_ALLOC_FAILED)) {
				ret = 1;
				goto DONE;
			}

			p_succ = (aclspv_wrd_t*)v_succ.m_p;
		}

		c_s = s_succ(p, p_succ, h_ctx);

		for(k = 0; k < c_s; ++k) {
			const aclspv_wrd_t t = p_succ[k];

			if(rw_num[t] < rd_off[t + 1u] - rd_off[t])
				rw_pred[rd_off[t] + rw_num[t]++] = p;
		}
	}

DONE:
	for(p = 0; p < c_n; ++p)
		rw_num[p] = ret ? 0 : rd_off[p + 1u] - rd_off[p];

	aclmem_fini(&v_succ);

	return ret;
}

/* ================================================================== */
/* the build                                                          */
/* ================================================================== */

void aclcur_dom_free(h_aclspv_ctx_t h_ctx) {
	ae2f_ifezerr(h_ctx)
		return;

	aclmem_fini(&h_ctx->m_dom.m_blk);
	aclmem_fini(&h_ctx->m_dom.m_cur);
	aclmem_fini(&h_ctx->m_dom.m_idx);
	aclmem_fini(&h_ctx->m_dom.m_work);
	aclmem_fini(&h_ctx->m_dom.m_pred);
	aclmem_fini(&h_ctx->m_dom.m_pred_pnum);
	aclmem_fini(&h_ctx->m_dom.m_pred_off);

	h_ctx->m_dom.m_num_blk		= 0;
	h_ctx->m_dom.m_from_cursor	= 0;
	h_ctx->m_dom.m_built		= 0;
	h_ctx->m_dom.m_bad		= 0;
}

aclspv_bool_t aclcur_dom_ready(const x_aclspv_ctx* ae2f_restrict h_ctx) {
	ae2f_ifezerr(h_ctx)
		return 0;

	/** no finished build: nothing to report, whatever the counts say. */
	unless(h_ctx->m_dom.m_built)
		return 0;

	unless(!h_ctx->m_dom.m_bad)
		return 0;

	/** a carve retires the bundle: it describes the graph it was built on. */
	return h_ctx->m_dom.m_from_cursor == h_ctx->m_num_cursor;
}

/** number the blocks the root reaches in reverse post-order, then compute the
 * immediate dominators, then publish the public shape. */
static aclspv_compile_t s_analyse(h_aclspv_ctx_t h_ctx) {
	const aclspv_wrd_t		c_n = h_ctx->m_dom.m_num_blk;
	aclcur_dom_blk_t* ae2f_restrict	blk = (aclcur_dom_blk_t*)h_ctx->m_dom.m_blk.m_p;
	aclspv_wrd_t* ae2f_restrict	rpo = (aclspv_wrd_t*)h_ctx->m_dom.m_work.m_p;
	aclspv_wrd_t* ae2f_restrict	stack = rpo + c_n;
	aclspv_wrd_t* ae2f_restrict	colour = rpo + 2u * c_n;
	aclspv_wrd_t* ae2f_restrict	idom = rpo + 3u * c_n;

	/** the loop pass scratch: the "reaches the latch" half, and the walk
	 * stack that fills it. sized once, reused per loop. */
	aclspv_wrd_t* ae2f_restrict	stride = rpo + 4u * c_n;
	aclspv_wrd_t* ae2f_restrict	mark = rpo + 5u * c_n;

	/** the predecessor table, CSR form: pnum[b] slots starting at off[b]. */
	aclspv_wrd_t* ae2f_restrict	pred = (aclspv_wrd_t*)h_ctx->m_dom.m_pred.m_p;
	aclspv_wrd_t* ae2f_restrict	pnum = (aclspv_wrd_t*)h_ctx->m_dom.m_pred_pnum.m_p;
	aclspv_wrd_t* ae2f_restrict	off = (aclspv_wrd_t*)h_ctx->m_dom.m_pred_off.m_p;
	aclspv_wrd_t			n_sp = 0;
	aclspv_wrd_t			n_post = 0;
	aclspv_wrd_t			c_root;

	/** scratch successor list for s_succ / s_pred_fill; sized to the largest
	 * terminator target list in the graph. */
	aclspv_wrd_t			succ_cap = 0;
	x_aclspv_vec			v_succ;
	aclspv_wrd_t* ae2f_restrict	p_succ;
	aclspv_wrd_t			b_i;

	aclmem_init(&v_succ, h_ctx);

	for(b_i = 0; b_i < c_n; ++b_i) {
		const aclspv_wrd_t c_need = s_succ_count(b_i, h_ctx);

		if(c_need > succ_cap)
			succ_cap = c_need;
	}

	if(s_aclmem_calloc2(&v_succ, succ_cap ? succ_cap : 1u, sizeof(aclspv_wrd_t), ACLSPV_COMPILE_ALLOC_FAILED))
		p_succ = 0;
	else
		p_succ = (aclspv_wrd_t*)v_succ.m_p;

	/** the root label is cursor node 0 (aclcur_cfg_root). a function whose
	 * first cursor is not a label has nothing to analyse from. */
	if(!p_succ
			|| !h_ctx->m_num_cursor
			|| s_get_buf_c(h_ctx)[ACLCUR_IDX_ROOT].m_class != ACLCUR_LBL)
		goto FAIL;

	c_root = s_blk_of(s_get_buf_c(h_ctx)[ACLCUR_IDX_ROOT].m_id, h_ctx);

	unless(c_root != ACLCUR_DOM_NIL)
		goto FAIL;

	{	aclspv_wrd_t b;

		for(b = 0; b < c_n; ++b) {
			blk[b].m_rpo	= ACLCUR_DOM_NIL;
			colour[b]	= 0;
			idom[b]		= ACLCUR_DOM_NIL;
		}
	}

	/** --- reverse post-order by iterative DFS --- */
	colour[c_root] = 1;
	stack[n_sp++] = c_root;

	while(n_sp) {
		const aclspv_wrd_t	c_blk = stack[n_sp - 1];
		aclspv_wrd_t*		succ = p_succ;
		const aclspv_wrd_t	c_num = s_succ(c_blk, succ, h_ctx);
		aclspv_wrd_t		k;
		aclspv_bool_t		c_pushed = 0;

		for(k = 0; k < c_num; ++k) {
			unless(colour[succ[k]] == 0)
				continue;

			colour[succ[k]] = 1;
			stack[n_sp++] = succ[k];
			c_pushed = 1;
			break;
		}

		unless(c_pushed) {
			colour[c_blk] = 2;
			rpo[n_post++] = c_blk;	/** finishing order, front of the array */
			--n_sp;
		}
	}

	/** reverse the finishing order into the numbering, in place: the result
	 * must be rpo[i] = post[n-1-i], and swapping the two halves does each
	 * slot once (a forward copy would read overwritten entries). */
	{
		aclspv_wrd_t i;

		for(i = 0; i < n_post / 2u; ++i) {
			const aclspv_wrd_t c_tmp = rpo[i];

			rpo[i] = rpo[n_post - 1u - i];
			rpo[n_post - 1u - i] = c_tmp;
		}
	}

	for(; n_post < c_n; ++n_post)
		rpo[n_post] = ACLCUR_DOM_NIL;	/** unreachable: no number */

	{
		aclspv_wrd_t i;

		for(i = 0; i < c_n; ++i)
			if(rpo[i] != ACLCUR_DOM_NIL)
				blk[rpo[i]].m_rpo = i;
	}

	/** the predecessor table, built once for both fixpoints below. pnum
	 * still holds the counts from s_pred_count: zero it so it can serve as
	 * the write cursor. */
	memset(pnum, 0, (size_t)c_n * sizeof(aclspv_wrd_t));

	if(s_pred_fill(pred, pnum, off, c_n, h_ctx))
		goto FAIL;
#ifdef ACLSPV_PREDDBG
	{ aclspv_wrd_t z; for(z=0;z<c_n;z++){ aclspv_wrd_t y; fprintf(stderr,"pred[%u] n=%u:",(unsigned)z,(unsigned)pnum[z]); for(y=0;y<pnum[z];y++) fprintf(stderr," %u",(unsigned)pred[off[z]+y]); fprintf(stderr,"\n"); } }
#endif

	/** --- immediate dominators (Cooper-Harvey-Kennedy) --- */
	{
		aclspv_bool_t	c_changed;
		aclspv_wrd_t	c_round = 0;

		idom[c_root] = c_root;

		do {
			aclspv_wrd_t i;

			c_changed = 0;

			for(i = 0; i < c_n; ++i) {
				const aclspv_wrd_t	b = rpo[i];
				aclspv_wrd_t		c_new = ACLCUR_DOM_NIL;
				aclspv_wrd_t		k;

				if(b == ACLCUR_DOM_NIL || b == c_root)
					continue;

				/** intersect the idoms of every processed predecessor. */
				for(k = 0; k < pnum[b]; ++k) {
					const aclspv_wrd_t q = pred[off[b] + k];
					aclspv_wrd_t a;
					aclspv_wrd_t d;

					/** a predecessor that has no idom yet is not processed;
					 * q == c_root is always processed (it is itself). */
					if(q != c_root && idom[q] == ACLCUR_DOM_NIL)
						continue;

					if(c_new == ACLCUR_DOM_NIL) {
						c_new = q;
						continue;
					}

					/** walk both up to their meeting point. rpo decreases at
					 * every step, so the walk terminates. */
					a = c_new;
					d = q;

					while(a != d) {
						while(blk[d].m_rpo > blk[a].m_rpo)
							d = idom[d];

						while(blk[a].m_rpo > blk[d].m_rpo)
							a = idom[a];
					}

					c_new = a;
				}

				unless(c_new != ACLCUR_DOM_NIL)
					continue;

				if(idom[b] != c_new) {
					idom[b] = c_new;
					c_changed = 1;
				}
			}

			/** a graph that never settles is a bug; the bound only exists
			 * so a malformed graph cannot spin forever. */
			if(++c_round > c_n + 2u)
				break;
		} while(c_changed);
	}

	/** --- natural loops. ---
	 *
	 * an edge q -> h is a BACK EDGE when h dominates q: h is the HEADER, q the
	 * LATCH. the header's natural loop is
	 *
	 *     { h } u { b : h dominates b, and b reaches the latch }
	 *
	 * BOTH halves are needed. dominance alone over-approximates — in
	 * `h -> b, h -> x, b -> h` the exit `x` is reached from `h`, so `h`
	 * dominates it too. requiring that b reach the LATCH excludes it: `x`
	 * leaves the loop and never comes back.
	 *
	 * each half is one O(E) walk per loop, done once here so every later
	 * query is free. `m_loop` keeps the INNERMOST header, so a nested body is
	 * not attributed to its outer loop.
	 */
	{
		aclspv_wrd_t i;

		for(i = 0; i < c_n; ++i) {
			blk[i].m_cycle = 0;

			/** the header's BLOCK INDEX while the pass runs; the publish step
			 * below converts it to an id. */
			blk[i].m_loop  = ACLCUR_DOM_NIL;
		}

		for(i = 0; i < c_n; ++i) {
			const aclspv_wrd_t c_latch = rpo[i];
			aclspv_wrd_t q;

			if(c_latch == ACLCUR_DOM_NIL)
				continue;

			/** the LATCH branches to the HEADER: the edge runs
			 * c_latch -> c_hdr, so the header is a SUCCESSOR of the latch.
			 * (asking for its predecessors would reverse the edge and make
			 * every forward entry into a loop look like a back edge). */
			{
				aclspv_wrd_t* succ = p_succ;
				const aclspv_wrd_t c_s = s_succ(c_latch, succ, h_ctx);

				for(q = 0; q < c_s; ++q) {
				const aclspv_wrd_t c_hdr = succ[q];
				aclspv_wrd_t h;

				/** the header dominates the latch, and the edge closes a
				 * cycle. dominance alone is not enough: it also holds for the
				 * forward edge out of the loop. */
				if(c_hdr == c_root || c_hdr == c_latch)
					continue;

				unless(s_dominates(c_hdr, c_latch, idom))
					continue;

				/** q is a header: mark the latch, then every block heading
				 * into it that q dominates — the backward walk is O(E), and the
				 * dominance test is what keeps the exit out. */
				memset(stride, 0, (size_t)c_n * sizeof(aclspv_wrd_t));
				stride[c_latch] = 1;

				{
					aclspv_wrd_t n_bfs = 0;

					mark[n_bfs++] = c_latch;

					while(n_bfs) {
						const aclspv_wrd_t c_cur = mark[--n_bfs];
						aclspv_wrd_t p;

						for(p = 0; p < pnum[c_cur]; ++p) {
							const aclspv_wrd_t c_p = pred[off[c_cur] + p];

							if(stride[c_p])
								continue;

							stride[c_p] = 1;
							mark[n_bfs++] = c_p;
						}
					}
				}

				for(h = 0; h < c_n; ++h) {
					if(!stride[h] || !s_dominates(c_hdr, h, idom))
						continue;

					blk[h].m_cycle = 1;

					/** INNERMOST wins: a nested header has a LARGER rpo than
					 * the header enclosing it (a dominator always precedes the
					 * blocks it dominates), so comparing rpo makes the choice
					 * independent of the order loops are visited in.
					 *
					 * m_loop keeps the HEADER's block index until the
					 * publish step turns it into an id, so this comparison
					 * needs no id -> index lookup. */
					if(blk[h].m_loop == ACLCUR_DOM_NIL
							|| blk[blk[h].m_loop].m_rpo < blk[c_hdr].m_rpo)
						blk[h].m_loop = c_hdr;
				}
				}
			}
		}
	}

	{
		aclspv_wrd_t b;

		for(b = 0; b < c_n; ++b) {
			blk[b].m_idom = (b == c_root || idom[b] == ACLCUR_DOM_NIL)
				? 0
				: s_id_of(idom[b], h_ctx);

			/** the loop header went in as an index; 0 means "in no loop". */
			blk[b].m_loop = (blk[b].m_loop == ACLCUR_DOM_NIL)
				? 0
				: s_id_of(blk[b].m_loop, h_ctx);
		}
	}

	aclmem_fini(&v_succ);

	return ACLSPV_COMPILE_OK;

FAIL:
	aclmem_fini(&v_succ);

	return ACLSPV_COMPILE_ALLOC_FAILED;
}

aclspv_wrd_t aclcur_dom_build(h_aclspv_ctx_t h_ctx) {
	const aclcur_t*		buf;
	aclspv_wrd_t		c_n = 0;
	aclspv_wrd_t		c_cap = 8;
	aclspv_wrd_t		i;
	aclcur_dom_blk_t*	p_blk;
	aclspv_wrd_t*		p_cur;
	aclspv_wrd_t*		p_idx;

	ae2f_ifezerr(h_ctx)
		return 0;

	if(aclcur_dom_ready(h_ctx))
		return h_ctx->m_dom.m_num_blk;

	aclcur_dom_free(h_ctx);

	buf = s_get_buf_c(h_ctx);

	for(i = 0; i < h_ctx->m_num_cursor; ++i)
		if(buf[i].m_class == ACLCUR_LBL)
			++c_n;

	/** NO BLOCKS. this is a settled answer, not a failure: there is no graph
	 * to analyse, and every query answers "unknown" because the bundle holds
	 * no block — which is exactly what an empty block table means. saying so
	 * explicitly is what keeps this branch independent of m_bad having been
	 * cleared by the aclcur_dom_free above; relying on that would make the
	 * answer a property of the call order rather than of the graph. */
	unless(c_n) {
		h_ctx->m_dom.m_bad = 0;

		/** a settled answer: this IS the analysis of an empty graph, so a
		 * later call at the same cursor count returns without re-scanning.
		 * m_built is what distinguishes it from "never built" — the count
		 * itself cannot, because 0 is a real cursor count. */
		h_ctx->m_dom.m_from_cursor	= h_ctx->m_num_cursor;
		h_ctx->m_dom.m_built		= 1;

		return 0;
	}

	/** from here the build can FAIL, and until it finishes it is not an
	 * answer: m_bad keeps every query conservative meanwhile. */
	h_ctx->m_dom.m_bad = 1;

	aclmem_init(&h_ctx->m_dom.m_blk, h_ctx);
	aclmem_init(&h_ctx->m_dom.m_cur, h_ctx);
	aclmem_init(&h_ctx->m_dom.m_idx, h_ctx);
	aclmem_init(&h_ctx->m_dom.m_work, h_ctx);
	aclmem_init(&h_ctx->m_dom.m_pred, h_ctx);
	aclmem_init(&h_ctx->m_dom.m_pred_pnum, h_ctx);
	aclmem_init(&h_ctx->m_dom.m_pred_off, h_ctx);

	while(c_cap < c_n * 2u)
		c_cap <<= 1;

	if(s_aclmem_calloc2(&h_ctx->m_dom.m_blk, c_n, sizeof(aclcur_dom_blk_t), ACLSPV_COMPILE_ALLOC_FAILED)
			|| s_aclmem_calloc2(&h_ctx->m_dom.m_cur, c_n, sizeof(aclspv_wrd_t), ACLSPV_COMPILE_ALLOC_FAILED)
			|| s_aclmem_calloc2(&h_ctx->m_dom.m_work, c_n * 6u, sizeof(aclspv_wrd_t), ACLSPV_COMPILE_ALLOC_FAILED)
			|| s_aclmem_calloc2(&h_ctx->m_dom.m_idx, c_cap * 2u, sizeof(aclspv_wrd_t), ACLSPV_COMPILE_ALLOC_FAILED)
			|| s_aclmem_calloc2(&h_ctx->m_dom.m_pred_pnum, c_n, sizeof(aclspv_wrd_t), ACLSPV_COMPILE_ALLOC_FAILED)
			|| s_aclmem_calloc2(&h_ctx->m_dom.m_pred_off, c_n + 1u, sizeof(aclspv_wrd_t), ACLSPV_COMPILE_ALLOC_FAILED))
		return 0;

	h_ctx->m_dom.m_idx_cap = c_cap;

	p_blk	= (aclcur_dom_blk_t*)h_ctx->m_dom.m_blk.m_p;
	p_cur	= (aclspv_wrd_t*)h_ctx->m_dom.m_cur.m_p;
	p_idx	= (aclspv_wrd_t*)h_ctx->m_dom.m_idx.m_p;

	/** fill the block table and the id map. */
	{
		aclspv_wrd_t k = 0;

		for(i = 0; i < h_ctx->m_num_cursor; ++i) {
			aclspv_wrd_t probe = 0;

			if(buf[i].m_class != ACLCUR_LBL)
				continue;

			p_blk[k].m_id	= buf[i].m_id;
			p_blk[k].m_rpo	= ACLCUR_DOM_NIL;
			p_blk[k].m_idom	= 0;
			p_blk[k].m_cycle	= 0;
			p_blk[k].m_loop	= 0;
			p_cur[k]		= i;	/** the block's CURSOR index */

			{
				aclspv_wrd_t h = (aclspv_wrd_t)(buf[i].m_id * 2654435761u) & (c_cap - 1u);

				while(p_idx[h] && probe++ < c_cap)
					h = (h + 1u) & (c_cap - 1u);

				unless(probe < c_cap)
					return 0;

				p_idx[h]		= buf[i].m_id;
				p_idx[c_cap + h]	= k;
			}

			++k;
		}

		h_ctx->m_dom.m_num_blk = k;
	}

	/** size the predecessor table from the graph: a count + offset pass
	 * over the terminators (which reads m_cur, so it runs after the block
	 * table is filled), then exactly one slot per edge. */
	if(s_pred_count(
				(aclspv_wrd_t*)h_ctx->m_dom.m_pred_pnum.m_p
				, (aclspv_wrd_t*)h_ctx->m_dom.m_pred_off.m_p
				, h_ctx->m_dom.m_num_blk
				, h_ctx))
		return 0;

	{
		const aclspv_wrd_t c_edges
			= ((const aclspv_wrd_t*)h_ctx->m_dom.m_pred_off.m_p)[h_ctx->m_dom.m_num_blk];

		if(s_aclmem_calloc2(&h_ctx->m_dom.m_pred, c_edges ? c_edges : 1u, sizeof(aclspv_wrd_t), ACLSPV_COMPILE_ALLOC_FAILED))
			return 0;
	}

	unless(s_analyse(h_ctx) == ACLSPV_COMPILE_OK)
		return 0;

	h_ctx->m_dom.m_from_cursor	= h_ctx->m_num_cursor;
	h_ctx->m_dom.m_built		= 1;
	h_ctx->m_dom.m_bad		= 0;

	return h_ctx->m_dom.m_num_blk;
}

const aclcur_dom_blk_t* aclcur_dom_find(
		aclcur_lblid_t		c_lbl,
		const x_aclspv_ctx*	ae2f_restrict h_ctx
		) {
	aclspv_wrd_t c_blk;

	if(!aclcur_dom_ready(h_ctx))
		return 0;

	c_blk = s_blk_of(c_lbl, h_ctx);

	if(c_blk == ACLCUR_DOM_NIL)
		return 0;

	return &((const aclcur_dom_blk_t*)h_ctx->m_dom.m_blk.m_p)[c_blk];
}

aclspv_bool_t aclcur_dom_dominates(
		aclcur_lblid_t		c_a,
		aclcur_lblid_t		c_b,
		h_aclspv_ctx_t		h_ctx
		) {
	aclcur_lblid_t c_cur = c_b;
	aclspv_wrd_t c_guard = 0;
	aclspv_wrd_t c_max;

	if(c_a == c_b)
		return 1;

	unless(aclcur_dom_ready(h_ctx))
		return 0;

	c_max = h_ctx->m_dom.m_num_blk + 1u;

	/** climb b's dominator chain: a dominates b exactly when it is on it. */
	while(c_cur && c_guard++ < c_max) {
		const aclcur_dom_blk_t* p = aclcur_dom_find(c_cur, h_ctx);

		unless(p)
			return 0;

		if(p->m_idom == c_a)
			return 1;

		unless(p->m_idom && p->m_idom != c_cur)
			return 0;

		c_cur = p->m_idom;
	}

	return 0;
}

aclspv_bool_t aclcur_dom_in_cycle(
		aclcur_lblid_t		c_lbl,
		h_aclspv_ctx_t		h_ctx
		) {
	aclspv_wrd_t c_blk;

	ae2f_ifezerr(h_ctx)
		return 0;

	unless(aclcur_dom_ready(h_ctx))
		return 0;

	c_blk = s_blk_of(c_lbl, h_ctx);

	unless(c_blk != ACLCUR_DOM_NIL)
		return 0;

	return ((const aclcur_dom_blk_t*)h_ctx->m_dom.m_blk.m_p)[c_blk].m_cycle;
}

aclspv_compile_t aclcur_dom_pass(h_aclspv_ctx_t h_ctx) {
	ae2f_ifezerr(h_ctx)
		return ACLSPV_COMPILE_PRM_INVAL_NIL;

	/** a build that reports 0 blocks on an EMPTY graph is success: there is
	 * nothing to analyse and every query answers "unknown" without a bundle.
	 * a build that fails to ALLOCATE says so through m_err, which is the
	 * only thing this pass should surface. */
	(void)++h_ctx->m_dom.m_num_run;

	unless(aclcur_dom_build(h_ctx))
		return h_ctx->m_err;

	return ACLSPV_COMPILE_OK;
}

aclcur_lblid_t aclcur_dom_loop_header(
		aclcur_lblid_t		c_lbl,
		h_aclspv_ctx_t		h_ctx
		) {
	aclspv_wrd_t c_blk;

	ae2f_ifezerr(h_ctx)
		return 0;

	unless(aclcur_dom_ready(h_ctx))
		return 0;

	c_blk = s_blk_of(c_lbl, h_ctx);

	unless(c_blk != ACLCUR_DOM_NIL)
		return 0;

	return ((const aclcur_dom_blk_t*)h_ctx->m_dom.m_blk.m_p)[c_blk].m_loop;
}
