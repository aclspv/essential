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

#include <acldef.h>
#include <aclmem.h>

/** logical clear: the vector's used size drops to zero, its capacity stays. */
static void s_clear_vec(x_aclspv_vec* ae2f_restrict v) {
	v->m_sz = 0;
}

/** dispose the vectors parked on a scratch stack, then empty the stack. */
static void s_clear_stck(
		x_aclspv_vec* ae2f_restrict	stck,
		aclspv_wrd_t* ae2f_restrict	num
		) {
	x_aclspv_vec* ae2f_restrict base = (x_aclspv_vec*)stck->m_p;

	while(*num) {
		(void)--*num;
		aclmem_fini(&base[*num]);
	}

	stck->m_sz = 0;
}

/** clear one context's module state. `m_usrcfg`, `m_ctx_base`, `m_ctx_sz`,
 * `m_diag`, `m_diag_push` and `m_ctx_slave` stay: they are not module state. */
static void s_clear_module(h_aclspv_ctx_t h_ctx) {
	h_ctx->m_err = ACLSPV_COMPILE_OK;

	h_ctx->m_num_constant_cache = 0;
	h_ctx->m_num_push_constant_func = 0;
	h_ctx->m_num_cursor = 0;
	h_ctx->m_num_type_uniques = 0;
	h_ctx->m_num_untyped_dt = 0;
	h_ctx->m_ssa_branch.m_num = 0;
	h_ctx->m_ssa_pred_cache.m_num = 0;
	h_ctx->m_ssa_pred_cap = 0;
	h_ctx->m_ssa_mslot_cap = 0;
	h_ctx->m_ssa_preds_cap = 0;
	h_ctx->m_ssa_preds_num = 0;
	h_ctx->m_ssa_phi.m_num = 0;
	h_ctx->m_ssa_entry.m_num = 0;
	h_ctx->m_ssa_entry.m_cap = 0;

	s_clear_vec(&h_ctx->m_constant_cache);
	s_clear_vec(&h_ctx->m_cursors);
	s_clear_vec(&h_ctx->m_ssa_branch.m_idx);
	s_clear_vec(&h_ctx->m_ssa_pred_cache.m_slot);
	s_clear_vec(&h_ctx->m_ssa_pred_blk);
	s_clear_vec(&h_ctx->m_ssa_live);
	s_clear_vec(&h_ctx->m_ssa_cov);
	s_clear_vec(&h_ctx->m_ssa_mslot);
	s_clear_vec(&h_ctx->m_ssa_preds);
	s_clear_vec(&h_ctx->m_ssa_phi.m_slot);
	s_clear_vec(&h_ctx->m_ssa_entry.m_slot);
	s_clear_vec(&h_ctx->m_ssa_visit);
	s_clear_vec(&h_ctx->m_opdedup);
	h_ctx->m_opdedup_num = 0;
	/** the bucket index holds RECORD indices: it is meaningless once the
	 * records are gone, so it is dropped with them. */
	s_clear_vec(&h_ctx->m_opdedup_bkt);
	h_ctx->m_opdedup_bkt_cap = 0;
	s_clear_vec(&h_ctx->m_cur_lbl_dfs);
	s_clear_vec(&h_ctx->m_cur_lbl_dfs_visit);
	s_clear_vec(&h_ctx->m_type_uniques);
	s_clear_vec(&h_ctx->m_untyped_dt);
	s_clear_vec(&h_ctx->m_dtor_scope);
	s_clear_vec(&h_ctx->m_tmp.m_v0);

	h_ctx->m_count.m_capability = 0;
	h_ctx->m_count.m_extinst = 0;
	h_ctx->m_count.m_ext = 0;
	h_ctx->m_count.m_memmodel = 0;
	h_ctx->m_count.m_entp = 0;
	h_ctx->m_count.m_execmode = 0;
	h_ctx->m_count.m_name = 0;
	h_ctx->m_count.m_name_symbol = 0;
	h_ctx->m_count.m_decorate = 0;
	h_ctx->m_count.m_types = 0;
	h_ctx->m_count.m_vars = 0;
	h_ctx->m_count.m_fndef = 0;
	h_ctx->m_count.m_fnimpl = 0;

	s_clear_vec(&h_ctx->m_section.m_capability);
	s_clear_vec(&h_ctx->m_section.m_extinst);
	s_clear_vec(&h_ctx->m_section.m_ext);
	s_clear_vec(&h_ctx->m_section.m_memmodel);
	s_clear_vec(&h_ctx->m_section.m_entp);
	s_clear_vec(&h_ctx->m_section.m_execmode);
	s_clear_vec(&h_ctx->m_section.m_name);
	s_clear_vec(&h_ctx->m_section.m_name_symbol);
	s_clear_vec(&h_ctx->m_section.m_decorate);
	s_clear_vec(&h_ctx->m_section.m_types);
	s_clear_vec(&h_ctx->m_section.m_vars);
	s_clear_vec(&h_ctx->m_section.m_fndef);
	s_clear_vec(&h_ctx->m_section.m_fnimpl);

	h_ctx->m_fnlist.m_num_entp = 0;
	h_ctx->m_fnlist.m_num_fn = 0;
	h_ctx->m_fnlist.m_num_fn_name = 0;
	h_ctx->m_fnlist.m_num_fn_static_name = 0;
	h_ctx->m_fnlist.m_num_fn_static = 0;

	s_clear_vec(&h_ctx->m_fnlist.m_fn);
	s_clear_vec(&h_ctx->m_fnlist.m_fn_static);
	s_clear_vec(&h_ctx->m_fnlist.m_entp);
	s_clear_vec(&h_ctx->m_fnlist.m_fn_name);
	s_clear_vec(&h_ctx->m_fnlist.m_fn_static_name);

	/** module ids restart after the reserved prefix; the default-type id
	 * cache is stale as soon as the type section is gone. */
	h_ctx->m_id_rsvd = ACLSPV_ID_END;
	aclmemzero(h_ctx->m_id_defaults, sizeof(h_ctx->m_id_defaults));

	h_ctx->m_vk_untyped_ready = 0;
	h_ctx->m_vk_desc_heap_ready = 0;
	h_ctx->m_gen_alias = 0;
	h_ctx->m_this = 0;

	h_ctx->m_ocl_builtin.m_num = 0;

	/** no source has vouched for the cleared module yet. */
	aclmemzero(&h_ctx->m_root_built, sizeof(h_ctx->m_root_built));
	aclmemzero(&h_ctx->m_inline, sizeof(h_ctx->m_inline));

	h_ctx->m_work_nxt = 0;
	h_ctx->m_work_data = 0;
	h_ctx->m_stmtexpr = 0;

	h_ctx->m_diag_msg = 0;
	h_ctx->m_diag_msg_num = 0;
	h_ctx->m_in_diag_push = 0;

	/** the expression scratch is empty outside body emission; the parked
	 * vectors own buffers, so dispose them instead of dropping the count. */
	s_clear_vec(&h_ctx->m_body.m_bootscale);
	s_clear_vec(&h_ctx->m_body.m_cmdcountstck);
	s_clear_stck(&h_ctx->m_body.m_bootscale_stck
			, &h_ctx->m_body.m_num_bootscale_stck);
	s_clear_stck(&h_ctx->m_body.m_cmdcountstck_stck
			, &h_ctx->m_body.m_num_cmdcountstck_stck);
}

ACLSPV_ABI_LINK aclspv_compile_t aclspv_ctx_clear(h_aclspv_ctx_t h_ctx) {
	ae2f_ifezerr(h_ctx) return ACLSPV_COMPILE_PRM_INVAL_NIL;

	if(aclspv_compile_is_abort(h_ctx->m_err))
		return h_ctx->m_err;

	s_clear_module(h_ctx);
	if(h_ctx->m_ctx_slave)
		s_clear_module(h_ctx->m_ctx_slave);

	return h_ctx->m_err;
}
