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

#include <aclspv.h>
#include <aclmem.h>
#include <aclcfg/init.h>

#include <aclutil/scale.h>
#include <ae2f/cc/arg_sarr.h>
#include <aclctx/err.h>

/** dispose a parked-scratch stack: every element still on it owns a buffer. */
static void s_fini_vecstck(x_aclspv_vec* ae2f_restrict stck, aclspv_wrd_t* ae2f_restrict num) {
	x_aclspv_vec* ae2f_restrict base = (x_aclspv_vec* ae2f_restrict)stck->m_p;

	while(*num) {
		(void)--*num;
		aclmem_fini(&base[*num]);
	}

	aclmem_fini(stck);
	*num = 0;
}

static void s_fini_vectors(h_aclspv_ctx_t d) {
	aclmem_fini(&d->m_constant_cache);
	aclmem_fini(&d->m_type_uniques);
	aclmem_fini(&d->m_untyped_dt);
	aclmem_fini(&d->m_cursors);
	aclmem_fini(&d->m_cursors_out);
	aclmem_fini(&d->m_cur_idmap.m_slot);
	aclmem_fini(&d->m_ssa_branch.m_idx);
	aclmem_fini(&d->m_ssa_pred_cache.m_slot);
	aclmem_fini(&d->m_ssa_pred_blk);
	aclmem_fini(&d->m_ssa_live);
	aclmem_fini(&d->m_ssa_cov);
	aclmem_fini(&d->m_ssa_mslot);
	aclmem_fini(&d->m_ssa_preds);
	aclmem_fini(&d->m_ssa_phi.m_slot);
	aclmem_fini(&d->m_ssa_entry.m_slot);
	aclmem_fini(&d->m_ssa_visit);
	aclmem_fini(&d->m_opdedup);
	aclmem_fini(&d->m_opdedup_bkt);

	aclmem_fini(&d->m_cur_lbl_dfs);
	aclmem_fini(&d->m_cur_lbl_dfs_visit);

	aclmem_fini(&d->m_fnlist.m_entp);
	aclmem_fini(&d->m_fnlist.m_fn);
	aclmem_fini(&d->m_fnlist.m_fn_static);
	aclmem_fini(&d->m_fnlist.m_fn_name);
	aclmem_fini(&d->m_fnlist.m_fn_static_name);
	aclmem_fini(&d->m_dtor_scope);

	aclmem_fini(&d->m_tmp.m_v0);
	aclmem_fini(&d->m_body.m_bootscale);
	aclmem_fini(&d->m_body.m_cmdcountstck);

	s_fini_vecstck(&d->m_body.m_bootscale_stck, &d->m_body.m_num_bootscale_stck);
	s_fini_vecstck(&d->m_body.m_cmdcountstck_stck, &d->m_body.m_num_cmdcountstck_stck);

	aclmem_fini(&d->m_section.m_capability);
	aclmem_fini(&d->m_section.m_decorate);
	aclmem_fini(&d->m_section.m_entp);
	aclmem_fini(&d->m_section.m_fndef);
	aclmem_fini(&d->m_section.m_execmode);
	aclmem_fini(&d->m_section.m_ext);
	aclmem_fini(&d->m_section.m_memmodel);
	aclmem_fini(&d->m_section.m_extinst);
	aclmem_fini(&d->m_section.m_name);
	aclmem_fini(&d->m_section.m_name_symbol);
	aclmem_fini(&d->m_section.m_types);
	aclmem_fini(&d->m_section.m_vars);
	aclmem_fini(&d->m_section.m_fnimpl);
	return;
}

ACLSPV_ABI_LINK void aclspv_fini_ctx(
		const h_aclspv_ctx_t	d_ctx
		) {
	aclspv_compile_t	E = d_ctx->m_err;

	if(d_ctx->m_ctx_slave) {
		s_fini_vectors(d_ctx->m_ctx_slave);
		d_ctx->m_ctx_slave->m_usrcfg.m_free(
				d_ctx->m_ctx_slave->m_ctx_base
				, d_ctx->m_ctx_slave->m_ctx_sz
				, d_ctx->m_ctx_slave->m_usrcfg.m_usrdata);
	}

	s_fini_vectors(d_ctx);
	if(!E && d_ctx->m_err) E = d_ctx->m_err;

	aclmemzero(d_ctx, sizeof(x_aclspv_ctx));
	/** fini is not a failure site: the code is carried over for the caller
	 * to read, so it bypasses the trace. */
	d_ctx->m_err = E;
}

#include <aclemit/root.h>
#include <util/log.h>

#if	__ACLSPV_NO_MALLOC
#include <ae2f/Sys/pgalloc.h>
#endif



ae2f_inline_f static x_aclspv_ctx* s_ctx_malloc(const aclspv_usrcfg_t ae2fcc_arg_sarr_restrict(rd_usrcfg, 1)) {
	x_aclspv_ctx*	ctx;
	void*		base;
	aclspv_wrd_t sz_real;

	ctx = rd_usrcfg->m_malloc(
			sizeof(x_aclspv_ctx)
			, &sz_real
			, &base
			, rd_usrcfg->m_usrdata
			);

	ae2f_ifezerr(ctx) return 0;

	ctx->m_ctx_sz = sz_real;
	ctx->m_ctx_base = base;
	return ctx;
}

ACLSPV_ABI_LINK void aclspv_ctx_free(x_aclspv_ctx* d) { if(d) {
	aclspv_usrcfg_t cfg = d->m_usrcfg;
	aclspv_fini_ctx(d);
	if(d->m_ctx_base) cfg.m_free(d->m_ctx_base, d->m_ctx_sz, cfg.m_usrdata);
}}

static ae2f_inline_f aclspv_compile_t s_init_vectors(h_aclspv_ctx_t i_ctx) {
	aclmem_init(&i_ctx->m_constant_cache		, i_ctx);
	aclmem_init(&i_ctx->m_type_uniques		, i_ctx);
	aclmem_init(&i_ctx->m_untyped_dt		, i_ctx);
	aclmem_init(&i_ctx->m_cursors			, i_ctx);
	aclmem_init(&i_ctx->m_cursors_out		, i_ctx);
	aclmem_init(&i_ctx->m_cur_idmap.m_slot		, i_ctx);
	aclmem_init(&i_ctx->m_ssa_branch.m_idx		, i_ctx);
	aclmem_init(&i_ctx->m_ssa_pred_cache.m_slot	, i_ctx);
	aclmem_init(&i_ctx->m_ssa_pred_blk		, i_ctx);
	aclmem_init(&i_ctx->m_ssa_live			, i_ctx);
	aclmem_init(&i_ctx->m_ssa_cov			, i_ctx);
	aclmem_init(&i_ctx->m_ssa_mslot			, i_ctx);
	aclmem_init(&i_ctx->m_ssa_preds			, i_ctx);
	aclmem_init(&i_ctx->m_ssa_phi.m_slot		, i_ctx);
	aclmem_init(&i_ctx->m_ssa_entry.m_slot		, i_ctx);
	aclmem_init(&i_ctx->m_ssa_visit			, i_ctx);
	aclmem_init(&i_ctx->m_opdedup			, i_ctx);
	aclmem_init(&i_ctx->m_opdedup_bkt		, i_ctx);

	aclmem_init(&i_ctx->m_cur_lbl_dfs			, i_ctx);
	aclmem_init(&i_ctx->m_cur_lbl_dfs_visit		, i_ctx);

	aclmem_init(&i_ctx->m_fnlist.m_fn			, i_ctx);
	aclmem_init(&i_ctx->m_fnlist.m_fn_static		, i_ctx);
	aclmem_init(&i_ctx->m_fnlist.m_entp		, i_ctx);
	aclmem_init(&i_ctx->m_fnlist.m_fn_name		, i_ctx);
	aclmem_init(&i_ctx->m_fnlist.m_fn_static_name	, i_ctx);
	aclmem_init(&i_ctx->m_dtor_scope		, i_ctx);

	aclmem_init(&i_ctx->m_section.m_capability	, i_ctx);
	aclmem_init(&i_ctx->m_section.m_entp		, i_ctx);
	aclmem_init(&i_ctx->m_section.m_ext		, i_ctx);
	aclmem_init(&i_ctx->m_section.m_memmodel	, i_ctx);
	aclmem_init(&i_ctx->m_section.m_extinst		, i_ctx);
	aclmem_init(&i_ctx->m_section.m_vars		, i_ctx);
	aclmem_init(&i_ctx->m_section.m_execmode		, i_ctx);
	aclmem_init(&i_ctx->m_section.m_fndef		, i_ctx);
	aclmem_init(&i_ctx->m_section.m_fnimpl		, i_ctx);
	aclmem_init(&i_ctx->m_section.m_types		, i_ctx);
	aclmem_init(&i_ctx->m_section.m_decorate		, i_ctx);
	aclmem_init(&i_ctx->m_section.m_name		, i_ctx);
	aclmem_init(&i_ctx->m_section.m_name_symbol	, i_ctx);

	aclmem_init(&i_ctx->m_tmp.m_v0			, i_ctx);
	aclmem_init(&i_ctx->m_body.m_bootscale			, i_ctx);
	aclmem_init(&i_ctx->m_body.m_cmdcountstck			, i_ctx);
	aclmem_init(&i_ctx->m_body.m_bootscale_stck		, i_ctx);
	aclmem_init(&i_ctx->m_body.m_cmdcountstck_stck		, i_ctx);
	i_ctx->m_body.m_num_bootscale_stck		= 0;
	i_ctx->m_body.m_num_cmdcountstck_stck		= 0;

	return i_ctx->m_err;
}

ACLSPV_ABI_LINK aclspv_compile_t aclspv_init_ctx(
		const h_aclspv_ctx_t	i_ctx,
		const aclspv_usrcfg_t*	ae2f_restrict	rd_usrcfg
		) {
	ae2f_ifezerr(i_ctx)
		return ACLSPV_COMPILE_PRM_INVAL_NIL;

	{
		void*		base = i_ctx->m_ctx_base;
		aclspv_wrd_t	sz_real = i_ctx->m_ctx_sz;

		aclmemzero(i_ctx, sizeof(*i_ctx));

		i_ctx->m_ctx_base = base;
		i_ctx->m_ctx_sz = sz_real;
	}

	rd_usrcfg ? (void)(i_ctx->m_usrcfg = *rd_usrcfg) : (void)0;
	i_ctx->m_usrcfg		= aclcfg_setup_usrcfg(i_ctx->m_usrcfg);
	i_ctx->m_id_rsvd		= ACLSPV_ID_END;

	{
		const aclspv_compile_t CFGERR = aclcfg_validate_usrcfg(&i_ctx->m_usrcfg);

		if(CFGERR) {
			_aclctx_err(i_ctx, CFGERR);
			return i_ctx->m_err;
		}
	}

	ae2f_ifnezerr(s_init_vectors(i_ctx))
		return i_ctx->m_err;

	ae2f_ifezerr(i_ctx->m_ctx_slave = s_ctx_malloc(&i_ctx->m_usrcfg)) {
		_aclctx_err(i_ctx, ACLSPV_COMPILE_ALLOC_FAILED);
		return i_ctx->m_err;
	}

	{
		/** `s_ctx_malloc` records the block in the slave: keep the record
		 * across the zero below, or `aclspv_fini_ctx` has nothing to free. */
		void* const base = i_ctx->m_ctx_slave->m_ctx_base;
		const aclspv_wrd_t sz = i_ctx->m_ctx_slave->m_ctx_sz;

		aclmemzero(i_ctx->m_ctx_slave, sizeof(*i_ctx->m_ctx_slave));
		i_ctx->m_ctx_slave->m_ctx_base = base;
		i_ctx->m_ctx_slave->m_ctx_sz = sz;
	}

	i_ctx->m_ctx_slave->m_usrcfg = i_ctx->m_usrcfg;
	i_ctx->m_ctx_slave->m_usrcfg.m_is_slave = 1;
	/** the same id base as the main context: a sub-context builds real
	 * type ids, and 0 is not a valid id. */
	i_ctx->m_ctx_slave->m_id_rsvd = ACLSPV_ID_END;

	ae2f_ifezerr(s_init_vectors(i_ctx->m_ctx_slave)) {
		_aclctx_err(i_ctx, i_ctx->m_ctx_slave->m_err);
		return i_ctx->m_err;
	}

	return i_ctx->m_err;
}

ACLSPV_ABI_LINK ae2f_retnew1(aclspv_ctx_free) x_aclspv_ctx* aclspv_ctx_make(const aclspv_usrcfg_t* ae2f_restrict rd_usrcfg) {
	aclspv_usrcfg_t usrcfg;
	aclmemzero(&usrcfg, sizeof(aclspv_usrcfg_t));
	if(rd_usrcfg) usrcfg = *rd_usrcfg;
	usrcfg = aclcfg_setup_usrcfg(usrcfg);

	{
		x_aclspv_ctx* const ctx = s_ctx_malloc(&usrcfg);
		ae2f_ifezerr(ctx) return 0;
		/** the init result is the first thing this context ever records;
		 * nothing can be traced yet, so it is stored directly. */
		ctx->m_err = aclspv_init_ctx(ctx, &usrcfg);
		return ctx;
	}
}
