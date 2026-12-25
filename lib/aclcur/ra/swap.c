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

/** @file aclcur/ra/swap.c
 * the double-buffered cursor storage and the narrow cache invalidate.
 *
 * a pass that adds or removes nodes writes into m_cursors_out instead of the
 * live graph, so the next pass never observes a half-written buffer and a
 * failed pass rolls back by simply not swapping. the swap is a SHALLOW copy of
 * the two vecs: the buffers trade places, nothing is duplicated.
 *
 * every derived index into the cursor buffer must be dropped by the swap — the
 * id map, the SSA caches, the opdedup scratch. they are documented as
 * rebuild-on-demand (reset per function, see aclcur/common.h), so dropping
 * them is the same operation the function boundary already performs. the
 * emitted sections, the type tables and the counts are NOT touched: they do not
 * index the cursor buffer.
 * */

#include "./ra.h"
#include "./term.h"
#include "../util.h"
#include "../idmap.h"
#include "../common.h"

#include <aclmem.h>
#include <util/log.h>

/** drop one vec and keep it bound to the context it belongs to.
 *
 * the swap is the function boundary's operation: the caches are emptied, not
 * unbound. a later fill grows the vec through its own m_ctx — `aclmem_fini`
 * clears that binding, and the next grow would deref a null context (the
 * m_cursors_out buffer is reused the same way and keeps its binding too). */
static void s_swap_vec(x_aclspv_vec* ae2f_restrict v, h_aclspv_ctx_t h_ctx) {
	aclmem_fini(v);
	v->m_ctx = h_ctx;
}

aclspv_compile_t	aclcur_ra_swap_cursors(h_aclspv_ctx_t h_ctx) {
	x_aclspv_vec tmp;

	if(!h_ctx)
		return ACLSPV_COMPILE_OK;

	/** a rewriting pass is documented to FILL m_cursors_out. an empty write
	 * buffer means the pass declared m_rewrites and then built nothing, and
	 * swapping it in would replace the whole graph with an empty buffer — the
	 * function would silently emit as nothing. refuse instead: the caller
	 * sees the error and the graph it had is untouched. */
	if(!h_ctx->m_cursors_out.m_sz) {
		err_puts("[aclcur::ra::swap] a rewriting pass produced an empty cursor "
				"buffer; refusing to swap it in");
		h_ctx->m_err = ACLSPV_COMPILE_UNHANDLED;
		return h_ctx->m_err;
	}

	/** the buffers trade places. the vetro fields carry their own allocator
	 * context, so a plain struct swap keeps each one paired with the
	 * allocator that granted it. */
	tmp		= h_ctx->m_cursors;
	h_ctx->m_cursors	= h_ctx->m_cursors_out;
	h_ctx->m_cursors_out	= tmp;

	/** the write buffer is now the graph the pass was HANDED: it holds no
	 * staged output. m_sz == 0 is the "nothing staged" sentinel the pipeline
	 * tests (see ra.c), so a no-op rewriting pass that follows this one does
	 * not swap this stale buffer back in. the storage is kept (m_sz_real) and
	 * reused by the next staging pass. */
	h_ctx->m_cursors_out.m_sz = 0;

	/** the node count is a property of the live buffer. */
	h_ctx->m_num_cursor = (aclspv_wrd_t)(
			h_ctx->m_cursors.m_sz / sizeof(aclcur_t));

	/** every derived index into it is now wrong. narrow on purpose: only the
	 * cursor-derived caches, never the emitted module state. */
	h_ctx->m_cur_idmap.m_cap = 0;
	h_ctx->m_cur_idmap.m_num = 0;
	s_swap_vec(&h_ctx->m_cur_idmap.m_slot, h_ctx);

	h_ctx->m_ssa_branch.m_num = 0;
	s_swap_vec(&h_ctx->m_ssa_branch.m_idx, h_ctx);

	h_ctx->m_ssa_pred_cache.m_num = 0;
	s_swap_vec(&h_ctx->m_ssa_pred_cache.m_slot, h_ctx);
	s_swap_vec(&h_ctx->m_ssa_pred_blk, h_ctx);
	h_ctx->m_ssa_pred_cap = 0;

	s_swap_vec(&h_ctx->m_ssa_live, h_ctx);
	h_ctx->m_ssa_live_num = 0;

	s_swap_vec(&h_ctx->m_ssa_preds, h_ctx);
	h_ctx->m_ssa_preds_cap = 0;
	h_ctx->m_ssa_preds_num = 0;

	s_swap_vec(&h_ctx->m_ssa_mslot, h_ctx);
	h_ctx->m_ssa_mslot_cap = 0;

	s_swap_vec(&h_ctx->m_ssa_cov, h_ctx);

	h_ctx->m_ssa_phi.m_num = 0;
	s_swap_vec(&h_ctx->m_ssa_phi.m_slot, h_ctx);

	h_ctx->m_ssa_entry.m_cap = 0;
	h_ctx->m_ssa_entry.m_num = 0;
	s_swap_vec(&h_ctx->m_ssa_entry.m_slot, h_ctx);

	s_swap_vec(&h_ctx->m_ssa_visit, h_ctx);
	h_ctx->m_ssa_visit_num = 0;

	s_swap_vec(&h_ctx->m_opdedup, h_ctx);
	h_ctx->m_opdedup_num = 0;
	/** drops the bucket index built over those records. */
	s_swap_vec(&h_ctx->m_opdedup_bkt, h_ctx);
	h_ctx->m_opdedup_bkt_cap = 0;

	s_swap_vec(&h_ctx->m_cur_lbl_dfs, h_ctx);
	s_swap_vec(&h_ctx->m_cur_lbl_dfs_visit, h_ctx);

	/** REBUILD THE ID MAP. it was just dropped, and it is NOT rebuilt on
	 * demand: aclcur_get_node resolves an id through it and answers "no such
	 * node" while the map is empty (idmap.c: a zero capacity is a miss). every
	 * reader after the swap — the emit pass above all — would then fail to find
	 * nodes that are present. one pass over the buffer restores it.
	 *
	 * a slot with id 0 belongs to nothing (an unclaimed tail), so it is left
	 * out; key 0 is the map's empty sentinel. */
	{
		aclspv_wrd_t i;

		for(i = 0; i < h_ctx->m_num_cursor; ++i) {
			h_aclcur_t p = &((aclcur_t*)h_ctx->m_cursors.m_p)[i];

			if(!p->m_id)
				continue;

			if(aclcur_idmap_put(h_ctx, p->m_id, i))
				return h_ctx->m_err;
		}
	}

	/** the termination analysis described the old buffer too. it is dropped
	 * (not just marked stale by its cursor count) because a rewritten buffer
	 * may have the SAME count. */
	aclcur_term_free(h_ctx);

	/** the bundle describes the old buffer. */
	aclcur_ra_invalidate(h_ctx);

	return h_ctx->m_err;
}
