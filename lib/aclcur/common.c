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

#include "./common.h"
#include "./util.h"
#include "./lbl.h"
#include "./idmap.h"

#include <aclctx/id.h>
#include <aclmem.h>

aclspv_id_t	aclcur_cfg_node2(aclspv_id_reserved_t c_newid, h_aclspv_ctx_t h_ctx, aclspv_bool_t c) {
	ae2f_ifezerr(h_ctx)
		return 0;

	ae2f_ifezerr(s_get_buf(h_ctx))
		return 0;

	/** a RESERVED node, when one exists, is always the freshly appended
	 * tail: an append only happens when no reserved node is present, and a
	 * further append would claim that tail instead of adding another. so
	 * the whole-buffer search is a single O(1) probe of the last slot. */
	if(h_ctx->m_num_cursor) {
		const h_aclcur_t p = &s_get_buf(h_ctx)[h_ctx->m_num_cursor - 1];

		if(p->m_class == ACLCUR_RESERVED)
			return p->m_id;
	}

	ae2f_ifnezerr(s_aclmem_cgrow2(
				&h_ctx->m_cursors
				, ++h_ctx->m_num_cursor
				, sizeof(aclcur_t)
				, ACLSPV_COMPILE_ALLOC_FAILED
				)) return 0;

	{
		const h_aclcur_t p = &s_get_buf(h_ctx)[h_ctx->m_num_cursor - 1];
		aclmemzero(p, sizeof(*p));

		if(h_ctx->m_num_cursor > 1) {
			const h_aclcur_t p_prv = &p[-1];
			p->m_depth = p_prv->m_depth;	/** true on most cases */
		}

		/** skip? */
		if(h_ctx->m_num_cursor > 1) {
			h_aclcur_t p1 = &p[-1];
			p->m_num_skip_prv = c ? p1->m_num_skip_prv + 1 : 0;
			p1 = &p1[-p1->m_num_skip_prv - 1];
			for(; p1 < p; ++p1) {
				p1->m_num_skip += c;
			}
		}
	}

	{
		/** the cached open-label index is O(1); fall back to the graph walk
		 * only when it is not available (e.g. before the root exists). */
		h_aclcur_t p_lbl_cur	= aclcur_get_lbl_cur1(h_ctx);
		h_aclcur_t p = &s_get_buf(h_ctx)[h_ctx->m_num_cursor - 1];

		unless(p_lbl_cur)
			p_lbl_cur = aclcur_get_lbl_last1(h_ctx);

		ae2f_ifezerr(p_lbl_cur) return 0;

		if(p != p_lbl_cur) {
			++p_lbl_cur->m_d.m_lbl.m_nop;
			p->m_lbl = p_lbl_cur->m_id;
		}

		{
			const aclspv_id_t id = c_newid ? c_newid : aclctx_newid(h_ctx);

			p->m_id = id;
			if(aclcur_idmap_put(h_ctx, id, h_ctx->m_num_cursor - 1))
				return 0;

			return id;
		}
	}

	ae2f_unreachable();
}

/** append a tracker node under the supplied band id: everything
 * aclcur_cfg_node2 does — depth inheritance, skip bookkeeping, label
 * stamping — minus two things:
 *
 *  - the RESERVED-tail claim. a claim hands back a pending real node's
 *    slot and id, ignoring the band id: the tracker would steal the slot
 *    a real node was about to take, consuming one emitted id and shifting
 *    every id after it. a tracker takes a fresh slot, always.
 *  - the aclctx_newid draw: the caller supplies the band id.
 *
 * the label stamping is what makes a tracker a block member, and it is
 * load-bearing: every block-tail computation is an offset into the buffer
 * from the label node (p_lbl[m_nop - 1] — lbl/dfs.c, lbl/reach.c, the SSA
 * loop-carry, ra/live.c), so a tracker that sits in the buffer without
 * being counted shifts every tail of its block by one and the phi
 * machinery reads the wrong node as the terminator. a counted tracker is
 * harmless downstream — the emit pass and the liveness collectors both
 * skip the class — which is why counting it is safe where restoring
 * m_nop by hand after the append was not (see LIST.md, change 3a-3). */
aclcur_idn_t	aclcur_cfg_node_vtrack(aclcur_idn_t c_id, h_aclspv_ctx_t h_ctx) {
	ae2f_ifezerr(h_ctx)
		return 0;

	ae2f_ifezerr(s_get_buf(h_ctx))
		return 0;

	ae2f_ifnezerr(s_aclmem_cgrow2(
				&h_ctx->m_cursors
				, ++h_ctx->m_num_cursor
				, sizeof(aclcur_t)
				, ACLSPV_COMPILE_ALLOC_FAILED
				)) return 0;

	{
		const h_aclcur_t p = &s_get_buf(h_ctx)[h_ctx->m_num_cursor - 1];
		aclmemzero(p, sizeof(*p));

		if(h_ctx->m_num_cursor > 1) {
			const h_aclcur_t p_prv = &p[-1];
			p->m_depth = p_prv->m_depth;	/** true on most cases */
		}

		/** skip? — mirrors aclcur_cfg_node2's c == 0 path exactly: the
		 * tracker is not a skipped node, and it adds nothing to any skip
		 * run. the walk is a no-op at c == 0 and is kept byte-identical to
		 * the sibling so the two append bodies cannot drift. */
		if(h_ctx->m_num_cursor > 1) {
			h_aclcur_t p1 = &p[-1];
			p->m_num_skip_prv = 0;
			p1 = &p1[-p1->m_num_skip_prv - 1];
			for(; p1 < p; ++p1) {
				p1->m_num_skip += 0;
			}
		}
	}

	{
		/** the cached open-label index is O(1); fall back to the graph walk
		 * only when it is not available (e.g. before the root exists). */
		h_aclcur_t p_lbl_cur	= aclcur_get_lbl_cur1(h_ctx);
		h_aclcur_t p = &s_get_buf(h_ctx)[h_ctx->m_num_cursor - 1];

		unless(p_lbl_cur)
			p_lbl_cur = aclcur_get_lbl_last1(h_ctx);

		ae2f_ifezerr(p_lbl_cur) return 0;

		if(p != p_lbl_cur) {
			++p_lbl_cur->m_d.m_lbl.m_nop;
			p->m_lbl = p_lbl_cur->m_id;
		}

		p->m_id = c_id;
		if(aclcur_idmap_put(h_ctx, c_id, h_ctx->m_num_cursor - 1))
			return 0;

		return c_id;
	}
}

aclspv_bool_t aclcur_cfg_branch_note(aclcur_idx_t c_idx, h_aclspv_ctx_t h_ctx) {
	ae2f_ifezerr(h_ctx)
		return 1;

	ae2f_ifnezerr(s_aclmem_cgrow2(
				&h_ctx->m_ssa_branch.m_idx
				, h_ctx->m_ssa_branch.m_num + 1
				, sizeof(aclspv_wrd_t)
				, ACLSPV_COMPILE_ALLOC_FAILED
				))
		return 1;

	((aclspv_wrd_t* ae2f_restrict)h_ctx->m_ssa_branch.m_idx.m_p)[h_ctx->m_ssa_branch.m_num] = c_idx;
	(void)++h_ctx->m_ssa_branch.m_num;
	return 0;
}

ae2f_ccpure aclcur_t*	aclcur_get_node(aclcur_id_t c, const x_aclspv_ctx* ae2f_restrict h_ctx) {
	aclspv_wrd_t idx;

	ae2f_ifezerr(h_ctx)
		return 0;

	ae2f_ifezerr(s_get_buf(h_ctx))
		return 0;

	idx = aclcur_idmap_get(h_ctx, c);

	if(idx < h_ctx->m_num_cursor)
		return &s_get_buf(h_ctx)[idx];

	return 0;
}

aclcur_t* aclcur_get_node_prv(aclcur_id_t c, const x_aclspv_ctx* ae2f_restrict h_ctx) {
	h_aclcur_t p;
	aclspv_wrd_t pad;
	aclspv_wrd_t prvidx;

	ae2f_ifezerr(h_ctx)
		return 0;

	p = aclcur_get_node(c, h_ctx);
	pad = (aclspv_wrd_t)(p - s_get_buf(h_ctx));
	prvidx = ae2f_expected(p) ? pad - 1 - p->m_num_skip_prv : 0xFFFFFFFF;
	return ae2f_expected_strict(prvidx < h_ctx->m_num_cursor) ? &s_get_buf(h_ctx)[prvidx] : 0;
}

aclcur_t* aclcur_get_node_nxt(aclcur_id_t c, const x_aclspv_ctx* ae2f_restrict h_ctx) {
	h_aclcur_t p;
	aclspv_wrd_t pad;
	aclspv_wrd_t nxtidx;

	ae2f_ifezerr(h_ctx)
		return 0;

	p = aclcur_get_node(c, h_ctx);
	pad = (aclspv_wrd_t)(p - s_get_buf(h_ctx));
	nxtidx = ae2f_expected(p) ? pad + 1 + p->m_num_skip : 0xFFFFFFFF;
	return ae2f_expected_strict(nxtidx < h_ctx->m_num_cursor) ? &s_get_buf(h_ctx)[nxtidx] : 0;
}

ae2f_ccpure aclcur_t* aclcur_get_node_idx(
		aclcur_idx_t			c_idx,
		const x_aclspv_ctx* ae2f_restrict h_ctx
		) {
	ae2f_ifezerr(h_ctx)				return 0;
	ae2f_ifnezerr_strict(c_idx == ACLCUR_IDX_INVAL)	return 0;
	ae2f_ifnezerr_strict(c_idx >= h_ctx->m_num_cursor)	return 0;

	return &s_get_buf(h_ctx)[c_idx];
}

ae2f_ccpure aclcur_idx_t aclcur_idx_of(
		aclcur_id_t			c_id,
		const x_aclspv_ctx* ae2f_restrict h_ctx
		) {
	aclspv_wrd_t idx;

	ae2f_ifezerr(h_ctx)	return ACLCUR_IDX_INVAL;

	idx = aclcur_idmap_get(h_ctx, c_id);
	return idx < h_ctx->m_num_cursor ? (aclcur_idx_t)idx : ACLCUR_IDX_INVAL;
}

ae2f_ccpure aclcur_id_t aclcur_id_of_idx(
		aclcur_idx_t			c_idx,
		const x_aclspv_ctx* ae2f_restrict h_ctx
		) {
	const aclcur_t* p = aclcur_get_node_idx(c_idx, h_ctx);
	return p ? p->m_id : 0;
}


CXCursor aclcur_set_cxcursor(aclcur_id_t c, const CXCursor c_cur, h_aclspv_ctx_t h_ctx) {
	aclcur_t* ae2f_restrict const p = aclcur_get_node(c, h_ctx);
	ae2f_ifezerr(p) return clang_getNullCursor();

	return clang_Cursor_isNull(c_cur)
		? p->m_cur
		: (p->m_cur = c_cur);
}
