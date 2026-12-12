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
 * MEMORY. four slices of exactly m_num_blk words each, except the id map:
 *
 *   m_dom.m_blk   : m_num_blk x aclcur_dom_blk_t   the public result
 *   m_dom.m_id    : m_num_blk x word               block index -> block id
 *   m_dom.m_work  : 4 * m_num_blk x word           rpo[], stack[], colour[],
 *                                                  idom[]
 *   m_dom.m_idx   : 2 * cap x word                 id -> block index
 * */

#include "./dom.h"
#include "../common.h"
#include "../util.h"

#include <aclmem.h>
#include <string.h>

/** a block names at most two branch targets, two structured targets, and a
 * switch's default + merge; the case list is capped by the same bound. */
#define	S_SUCC_CAP	8u

/* ================================================================== */
/* accessors                                                          */
/* ================================================================== */

static aclspv_id_t s_id_of(aclspv_wrd_t c_blk, const x_aclspv_ctx* ae2f_restrict h_ctx) {
	const aclspv_wrd_t* p = (const aclspv_wrd_t*)h_ctx->m_dom.m_id.m_p;

	if(!p || c_blk >= h_ctx->m_dom.m_num_blk)
		return ACLCUR_DOM_NIL;

	return p[c_blk];
}

/** id -> block index, or ACLCUR_DOM_NIL. open addressing over m_idx, whose
 * capacity is recovered from the vector's WORD count (m_sz is a count of
 * aclspv_wrd_t, not a byte count): `keys[cap]`, then `vals[cap]`. */
static aclspv_wrd_t s_blk_of(aclspv_id_t c_id, const x_aclspv_ctx* ae2f_restrict h_ctx) {
	const aclspv_wrd_t*	p;
	aclspv_wrd_t		c_cap;
	aclspv_wrd_t		k;
	aclspv_wrd_t		probe = 0;

	if(!c_id)
		return ACLCUR_DOM_NIL;

	/** the capacity is recorded, not derived: m_sz is a byte count (the
	 * mem helpers multiply by the element size), so deriving it from the
	 * vector length is a needless source of disagreement with the writer. */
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

static aclspv_wrd_t s_cursor_of(aclspv_id_t c_lbl, const x_aclspv_ctx* ae2f_restrict h_ctx) {
	const aclcur_t* p = s_get_buf_c(h_ctx);
	aclspv_wrd_t	i;

	for(i = 0; i < h_ctx->m_num_cursor; ++i)
		if(p[i].m_class == ACLCUR_LBL && p[i].m_id == c_lbl)
			return i;

	return ACLCUR_IDX_INVAL;
}

/* ================================================================== */
/* CFG                                                                */
/* ================================================================== */

/** the successors of the block carrying c_lbl, as block indices.
 *
 * the terminator is the last node of the block's region — the same
 * p_lbl[m_nop - 1] offset lbl/dfs.c and ra/live.c use. a terminator naming no
 * target (a return, an unreachable) has none: that is where the path ends.
 * merge / continue targets are edges too (EMIT_aclcur_jc branches to each),
 * and a target named twice is one edge. */
static aclspv_wrd_t s_succ(
		aclspv_id_t				c_lbl,
		aclspv_wrd_t				wr_out[],
		const x_aclspv_ctx* ae2f_restrict	h_ctx
		) {
	const aclspv_wrd_t	c_idx = s_cursor_of(c_lbl, h_ctx);
	const aclcur_t*		p_tail;
	aclspv_id_t		cand[S_SUCC_CAP];
	aclspv_wrd_t		n_cand = 0;
	aclspv_wrd_t		n_out = 0;
	aclspv_wrd_t		i;

	ae2f_ifnezerr(c_idx == ACLCUR_IDX_INVAL)
		return 0;

	p_tail = &s_get_buf_c(h_ctx)[c_idx + s_get_buf_c(h_ctx)[c_idx].m_d.m_lbl.m_nop - 1];

	switch(p_tail->m_class) {
		case ACLCUR_J:
			cand[n_cand++] = p_tail->m_d.m_j.m_lbl;
			break;

		case ACLCUR_JC:
			cand[n_cand++] = p_tail->m_d.m_jc.m_lbl_true;
			cand[n_cand++] = p_tail->m_d.m_jc.m_lbl_false;
			cand[n_cand++] = p_tail->m_d.m_jc.m_merge;
			cand[n_cand++] = p_tail->m_d.m_jc.m_continue;
			break;

		case ACLCUR_SW: {
			aclspv_wrd_t c = p_tail->m_d.m_sw.m_cases_head;

			cand[n_cand++] = p_tail->m_d.m_sw.m_default;
			cand[n_cand++] = p_tail->m_d.m_sw.m_merge;

			while(c && n_cand < S_SUCC_CAP) {
				const aclcur_t* p_case = aclcur_get_node_idx(c, h_ctx);

				if(!p_case || p_case->m_class != ACLCUR_SW_CASE)
					break;

				cand[n_cand++] = p_case->m_d.m_sw_case.m_lbl;
				c = p_case->m_d.m_sw_case.m_nxt;
			}
			break;
		}

		default:
			return 0;
	}

	for(i = 0; i < n_cand; ++i) {
		const aclspv_wrd_t c_to = s_blk_of(cand[i], h_ctx);
		aclspv_wrd_t	j;
		aclspv_bool_t	c_seen = 0;

		unless(c_to != ACLCUR_DOM_NIL)
			continue;

		for(j = 0; j < n_out; ++j)
			if(wr_out[j] == c_to)
				{ c_seen = 1; break; }

		if(!c_seen && n_out < S_SUCC_CAP)
			wr_out[n_out++] = c_to;
	}

	return n_out;
}

static aclspv_bool_t s_has_edge(
		aclspv_wrd_t		c_from,
		aclspv_wrd_t		c_to,
		const x_aclspv_ctx*	ae2f_restrict h_ctx
		) {
	aclspv_wrd_t	succ[S_SUCC_CAP];
	const aclspv_wrd_t c_n = s_succ(s_id_of(c_from, h_ctx), succ, h_ctx);
	aclspv_wrd_t	k;

	for(k = 0; k < c_n; ++k)
		if(succ[k] == c_to)
			return 1;

	return 0;
}

/* ================================================================== */
/* the build                                                          */
/* ================================================================== */

void aclcur_dom_free(h_aclspv_ctx_t h_ctx) {
	ae2f_ifezerr(h_ctx)
		return;

	aclmem_fini(&h_ctx->m_dom.m_blk);
	aclmem_fini(&h_ctx->m_dom.m_id);
	aclmem_fini(&h_ctx->m_dom.m_idx);
	aclmem_fini(&h_ctx->m_dom.m_work);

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
	aclspv_wrd_t			n_sp = 0;
	aclspv_wrd_t			n_post = 0;
	aclspv_wrd_t			c_root;

	/** the root label is cursor node 0 (aclcur_cfg_root). a function whose
	 * first cursor is not a label has nothing to analyse from. */
	unless(h_ctx->m_num_cursor && s_get_buf_c(h_ctx)[ACLCUR_IDX_ROOT].m_class == ACLCUR_LBL)
		return ACLSPV_COMPILE_OK;

	c_root = s_blk_of(s_get_buf_c(h_ctx)[ACLCUR_IDX_ROOT].m_id, h_ctx);

	unless(c_root != ACLCUR_DOM_NIL)
		return ACLSPV_COMPILE_OK;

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
		aclspv_wrd_t		succ[S_SUCC_CAP];
		const aclspv_wrd_t	c_num = s_succ(s_id_of(c_blk, h_ctx), succ, h_ctx);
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
				aclspv_wrd_t		q;

				if(b == ACLCUR_DOM_NIL || b == c_root)
					continue;

				/** intersect the idoms of every processed predecessor. */
				for(q = 0; q < c_n; ++q) {
					aclspv_wrd_t a;
					aclspv_wrd_t d;

					if(q == b)
						continue;

					/** a predecessor that has no idom yet is not processed;
					 * q == c_root is always processed (it is itself). */
					if(q != c_root && idom[q] == ACLCUR_DOM_NIL)
						continue;

					unless(s_has_edge(q, b, h_ctx))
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
	 * an edge q -> h is a BACK EDGE when h dominates q; h is the HEADER and q
	 * the LATCH. the header's natural loop is
	 *
	 *     { h } u { b : h dominates b, and b reaches the latch }
	 *
	 * BOTH halves are needed. dominance alone over-approximates: in
	 * `h -> b, h -> x, b -> h` the exit `x` is reached from `h`, so `h`
	 * dominates it, and it would be counted as a member — which is the
	 * mistake this comment used to make. requiring that the block reaches the
	 * LATCH excludes it, because `x` leads out of the loop and never back.
	 *
	 * the reachability half is a backward walk from the latch, so it is O(E)
	 * per loop and happens ONCE here — the point of the bundle is that a
	 * query afterwards costs nothing.
	 *
	 * `m_loop` records the header owning the block. a block in nested loops
	 * keeps its INNERMOST header, so a nested body is not attributed to the
	 * outer loop.
	 */
	{
		aclspv_wrd_t i;

		for(i = 0; i < c_n; ++i) {
			blk[i].m_cycle = 0;
			blk[i].m_loop  = 0;	/** 0: in no loop */
		}

		for(i = 0; i < c_n; ++i) {
			const aclspv_wrd_t c_latch = rpo[i];
			aclspv_wrd_t q;

			if(c_latch == ACLCUR_DOM_NIL)
				continue;

			for(q = 0; q < c_n; ++q) {
				aclspv_wrd_t h;
				aclspv_bool_t c_back = 0;

				if(q == ACLCUR_DOM_NIL || !s_has_edge(c_latch, q, h_ctx))
					continue;

				/** q heads a loop when it dominates the latch. */
				for(h = c_latch; h != ACLCUR_DOM_NIL; ) {
					if(h == q) { c_back = 1; break; }

					if(idom[h] == h || idom[h] == ACLCUR_DOM_NIL)
						break;

					h = idom[h];
				}

				unless(c_back)
					continue;

				/** the loop of q: blocks q dominates that reach the LATCH.
				 * `stride` marks the reach-the-latch half, backward from the
				 * latch over the edges, which is one pass per loop. */
				memset(stride, 0, (size_t)c_n * sizeof(aclspv_wrd_t));

				{
					aclspv_wrd_t n_bfs = 0;

					stride[c_latch] = 1;
					mark[n_bfs++] = c_latch;

					while(n_bfs) {
						const aclspv_wrd_t c_cur = mark[--n_bfs];
						aclspv_wrd_t p;

						/** every predecessor that can step here. */
						for(p = 0; p < c_n; ++p) {
							if(p == ACLCUR_DOM_NIL || stride[p])
								continue;

							if(!s_has_edge(p, c_cur, h_ctx))
								continue;

							stride[p] = 1;
							mark[n_bfs++] = p;
						}
					}
				}

				for(h = 0; h < c_n; ++h) {
					aclspv_wrd_t d;
					aclspv_bool_t c_dom = 0;

					/** on a path into the latch, or it is not on this loop. */
					unless(stride[h])
						continue;

					for(d = h; d != ACLCUR_DOM_NIL; ) {
						if(d == q) { c_dom = 1; break; }

						if(idom[d] == d || idom[d] == ACLCUR_DOM_NIL)
							break;

						d = idom[d];
					}

					unless(c_dom)
						continue;

					blk[h].m_cycle = 1;

					/** INNERMOST wins. a block can be in several loops at once
					 * (nested), and the header with the LARGER rpo is the deeper
					 * one: a dominator always has a smaller rpo than the blocks
					 * it dominates, so a nested header comes after its enclosing
					 * header. comparing rpo makes the choice independent of the
					 * order the loops are visited in, which "first writer wins"
					 * was not. */
					if(!blk[h].m_loop
							|| blk[s_blk_of(blk[h].m_loop, h_ctx)].m_rpo
								< blk[q].m_rpo)
						blk[h].m_loop = s_id_of(q, h_ctx);	/** index -> id */
				}
			}
		}
	}

	/** --- publish: the idom as an ID, so a caller compares labels --- */
	{
		aclspv_wrd_t b;

		for(b = 0; b < c_n; ++b)
			blk[b].m_idom = (b == c_root || idom[b] == ACLCUR_DOM_NIL)
				? 0
				: s_id_of(idom[b], h_ctx);
	}

	return ACLSPV_COMPILE_OK;
}

aclspv_wrd_t aclcur_dom_build(h_aclspv_ctx_t h_ctx) {
	const aclcur_t*		buf;
	aclspv_wrd_t		c_n = 0;
	aclspv_wrd_t		c_cap = 8;
	aclspv_wrd_t		i;
	aclcur_dom_blk_t*	p_blk;
	aclspv_wrd_t*		p_id;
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
	aclmem_init(&h_ctx->m_dom.m_id, h_ctx);
	aclmem_init(&h_ctx->m_dom.m_idx, h_ctx);
	aclmem_init(&h_ctx->m_dom.m_work, h_ctx);

	while(c_cap < c_n * 2u)
		c_cap <<= 1;

	if(s_aclmem_calloc2(&h_ctx->m_dom.m_blk, c_n, sizeof(aclcur_dom_blk_t), ACLSPV_COMPILE_ALLOC_FAILED)
			|| s_aclmem_calloc2(&h_ctx->m_dom.m_id, c_n, sizeof(aclspv_wrd_t), ACLSPV_COMPILE_ALLOC_FAILED)
			|| s_aclmem_calloc2(&h_ctx->m_dom.m_work, c_n * 6u, sizeof(aclspv_wrd_t), ACLSPV_COMPILE_ALLOC_FAILED)
			|| s_aclmem_calloc2(&h_ctx->m_dom.m_idx, c_cap * 2u, sizeof(aclspv_wrd_t), ACLSPV_COMPILE_ALLOC_FAILED))
		return 0;

	h_ctx->m_dom.m_idx_cap = c_cap;

	p_blk	= (aclcur_dom_blk_t*)h_ctx->m_dom.m_blk.m_p;
	p_id	= (aclspv_wrd_t*)h_ctx->m_dom.m_id.m_p;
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
			p_id[k]		= buf[i].m_id;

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
	aclspv_id_t c_cur = c_b;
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
