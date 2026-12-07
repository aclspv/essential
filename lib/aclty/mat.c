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

#include "./mat.h"
#include "./vec.h"
#include "./implutil.h"
#include "../aclty.h"

#include <util/log.h>
#include <aclctx/err.h>
#include <aclutil/emitx.h>
#include <aclctx/capability.h>
#include <aclctx/extension.h>
#include <aclval.h>
#include <aclval/spec.h>
#include <ae2f/pat/dbg.h>

#include <aclmem.h>

#include <ae2f/cc/pause.h>

/** 1 when same */
ae2f_inline_f ae2f_ccpure static aclspv_bool_t s_ndeq(
		const aclty_t* const ae2f_restrict A,
		const aclty_t* const ae2f_restrict B
		)
{
	if(B->m_class != ACLTY_MAT) return 0;

	if(B->m_info.m_mat.m_type != A->m_info.m_mat.m_type)
		return 0;

	if(B->m_info.m_mat.m_num_rows != A->m_info.m_mat.m_num_rows)
		return 0;

	if(B->m_info.m_mat.m_num_cols != A->m_info.m_mat.m_num_cols)
		return 0;

	if(B->m_info.m_mat.m_coop != A->m_info.m_mat.m_coop)
		return 0;

	if(B->m_info.m_mat.m_coop_scope != A->m_info.m_mat.m_coop_scope)
		return 0;

	if(B->m_info.m_mat.m_coop_use != A->m_info.m_mat.m_coop_use)
		return 0;

	if(B->m_info.m_mat.m_coop_scope_spec != A->m_info.m_mat.m_coop_scope_spec)
		return 0;

	if(B->m_info.m_mat.m_coop_use_spec != A->m_info.m_mat.m_coop_use_spec)
		return 0;

	return 1;
}

ae2f_inline_f ae2f_ccpure static aclspv_wrdcount_t s_find_node(
		const aclty_t* const ae2f_restrict rd_tar,
		const h_aclspv_ctx_t			h_ctx
		) {
	aclspv_wrdcount_t IDX = (h_ctx)->m_num_type_uniques;
	ae2f_ifezerr(h_ctx->m_type_uniques.m_p)
		return 0xFFFFFFFF;

	ae2f_ifnezerr((h_ctx)->m_num_type_uniques > (aclspv_wrd_t)(h_ctx->m_type_uniques.m_sz / sizeof(aclty_t)))
		return 0xFFFFFFFF;

	while(IDX--
			&& !s_ndeq(
				rd_tar
				, ((const aclty_t* ae2f_restrict)h_ctx->m_type_uniques.m_p) + IDX))
	{ ae2fcc_pause(); }

	return IDX;
}

ae2f_inline_f static struct __ret s_ret(const h_aclspv_ctx_t h_ctx, const aclty_t* ae2f_restrict rd_cxtp)
{
	aclspv_wrdcount_t	IDX = s_find_node(rd_cxtp, h_ctx);

	ae2f_ifezerr_strict(IDX == 0xFFFFFFFF) {
		struct	__ret		RET;
		RET.m_id	= __get_type_uniques(h_ctx)[IDX].m_id;
		RET.m_isfirst	= 0;
		return RET;
	}

	return s_ret_new(h_ctx, rd_cxtp, 0, 1);
}

struct aclutil_cxtp_matcfg_t	aclty_get_matcfg(
		const aclspv_id_t	c_ty_mat,
		const h_aclspv_ctx_t	h_ctx
		) {
	aclspv_wrd_t			IDX		= h_ctx->m_num_type_uniques;
	const aclty_t* const ae2f_restrict P	= h_ctx->m_type_uniques.m_p;

	ae2fpat_assertassume(h_ctx);
	ae2fpat_assertassume(P);

	ae2f_ifezerr(c_ty_mat) {
		struct aclutil_cxtp_matcfg_t	R = {0, 0, 0, 0, 0, 0, 0, 0};
		return R;
	}

	while(IDX--
			&& (P[IDX].m_class != ACLTY_MAT || P[IDX].m_type_id != c_ty_mat))
	{}

	ae2f_ifneznrm(IDX < h_ctx->m_num_type_uniques) {
		struct aclutil_cxtp_matcfg_t	R;
		R.m_ty_elm	= P[IDX].m_info.m_mat.m_type;
		R.m_num_rows	= P[IDX].m_info.m_mat.m_num_rows;
		R.m_num_cols	= P[IDX].m_info.m_mat.m_num_cols;
		R.m_coop	= P[IDX].m_info.m_mat.m_coop;
		R.m_coop_scope	= P[IDX].m_info.m_mat.m_coop_scope;
		R.m_coop_use	= P[IDX].m_info.m_mat.m_coop_use;
		R.m_coop_scope_spec = P[IDX].m_info.m_mat.m_coop_scope_spec;
		R.m_coop_use_spec   = P[IDX].m_info.m_mat.m_coop_use_spec;

		return R;
	} else {
		struct aclutil_cxtp_matcfg_t	R = {0, 0, 0, 0, 0, 0, 0, 0};
		return R;
	}

	ae2f_unreachable();
}

/** the SPIR-V type id of an existing matrix with the same SPIR-V shape, or 0.
 *
 * the shape is the component type, the row count and the column count: the
 * layout is a memory decoration, and a cooperative matrix is opaque, so
 * neither takes part in the SPIR-V type. two c types that agree on the shape
 * therefore share one OpTypeMatrix — declaring it twice would be a duplicate
 * type, which spir-v forbids.
 * */
static aclspv_id_t s_find_shape(
		const aclty_t* const ae2f_restrict rd_tar,
		const h_aclspv_ctx_t			h_ctx
		) {
	aclspv_wrdcount_t	IDX	= h_ctx->m_num_type_uniques;
	const aclty_t* ae2f_restrict	P	= h_ctx->m_type_uniques.m_p;

	ae2f_ifezerr(P)
		return 0;

	while(IDX--) {
		if(P[IDX].m_class != ACLTY_MAT)
			continue;

		if(P[IDX].m_info.m_mat.m_type != rd_tar->m_info.m_mat.m_type)
			continue;

		if(P[IDX].m_info.m_mat.m_num_rows != rd_tar->m_info.m_mat.m_num_rows)
			continue;

		if(P[IDX].m_info.m_mat.m_num_cols != rd_tar->m_info.m_mat.m_num_cols)
			continue;

		/** an ORDINARY matrix and a COOPERATIVE one can agree on component
		 * and shape and still be two different SPIR-V types — `OpTypeMatrix`
		 * and `OpTypeCooperativeMatrixKHR`. sharing their id would make a
		 * plain subscript see a cooperative matrix. */
		if(P[IDX].m_info.m_mat.m_coop != rd_tar->m_info.m_mat.m_coop)
			continue;

		if(P[IDX].m_info.m_mat.m_coop) {
			/** two cooperative types are the same SPIR-V type only when
			 * their scope and use agree as well. */
			if(P[IDX].m_info.m_mat.m_coop_scope != rd_tar->m_info.m_mat.m_coop_scope)
				continue;

			if(P[IDX].m_info.m_mat.m_coop_use != rd_tar->m_info.m_mat.m_coop_use)
				continue;

			if(P[IDX].m_info.m_mat.m_coop_scope_spec
					!= rd_tar->m_info.m_mat.m_coop_scope_spec)
				continue;

			if(P[IDX].m_info.m_mat.m_coop_use_spec
					!= rd_tar->m_info.m_mat.m_coop_use_spec)
				continue;
		}

		return P[IDX].m_id;
	}

	return 0;
}

/** one cooperative type operand as an ID of a 32-bit integer constant.
 *
 * the operands of `OpTypeCooperativeMatrixKHR` are IDS, not literals. `&id`
 * names a specialization constant — resolved to the SPEC DECLARATION the module
 * made for that id, or minted here when the module has none — and a literal
 * becomes an ordinary constant. see aclspv_execmode* for the same sigils.
 * */
static aclspv_id_t s_coop_operand(
		const aclspv_wrd_t	c_val,
		const aclspv_bool_t	c_is_spec,
		const h_aclspv_ctx_t	h_ctx
		) {
	if(!c_is_spec)
		return aclval_cfg_by_enum(c_val, h_ctx, ACLSPV_ID_I32);

	{
		aclval_spec_t nd = aclval_get_spec(h_ctx, c_val);

		if(nd.m_val)
			return nd.m_val;

		return aclval_cfg_spec_i32(c_val, 1, h_ctx);
	}
}

aclspv_id_t aclty_mk_mat(
		const aclspv_id_t	c_type_elm,
		const aclspv_wrd_t	c_num_rows,
		const aclspv_wrd_t	c_num_cols,
		const aclspv_wrd_t	c_coop,
		const aclspv_wrd_t	c_coop_scope,
		const aclspv_wrd_t	c_coop_use,
		const aclspv_bool_t	c_coop_scope_spec,
		const aclspv_bool_t	c_coop_use_spec,
		const h_aclspv_ctx_t	h_ctx
		)
{
	aclty_t		TAR;
	aclspv_id_t	COL_VEC = 0;

	aclctx_err_check(h_ctx)	return 0;
	ae2f_ifezerr(c_type_elm)	return 0;
	ae2f_ifezerr(c_num_rows)	return 0;
	ae2f_ifezerr(c_num_cols)	return 0;

	/** an ORDINARY matrix's column type must be a floating-point vector:
	 * that is what SPIR-V's OpTypeMatrix says. a COOPERATIVE matrix is its own
	 * type — `OpTypeCooperativeMatrixKHR` takes any numeric component, so an
	 * integer tile is legal and the arithmetic conversions name it. */
	if(c_coop) {
		ae2f_ifnezerr_strict(!aclty_is_sclr_num(c_type_elm)) {
			err_puts("[cxtp::mat] a cooperative matrix component must be numeric");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
			return 0;
		}
	}
	else ae2f_ifnezerr_strict(!aclty_is_sclr_flt(c_type_elm)) {
		err_puts("[cxtp::mat] a matrix component must be a float");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 0;
	}

	/** column type: a vector of c_num_rows components. its size and
	 * alignment are the matrix's stride and alignment. */
	if(!c_coop) {
		ae2f_ifezerr(COL_VEC = aclty_mk_vec(
					c_type_elm
					, c_num_rows
					, h_ctx))
			return 0;
	}

	aclmemzero(&TAR, sizeof(TAR));

	TAR.m_class				= ACLTY_MAT;
	TAR.m_info.m_mat.m_type			= c_type_elm;
	TAR.m_info.m_mat.m_num_rows		= c_num_rows;
	TAR.m_info.m_mat.m_num_cols		= c_num_cols;
	TAR.m_info.m_mat.m_coop			= c_coop;
	TAR.m_info.m_mat.m_coop_scope		= c_coop_scope;
	TAR.m_info.m_mat.m_coop_use		= c_coop_use;
	TAR.m_info.m_mat.m_coop_scope_spec	= c_coop_scope_spec;
	TAR.m_info.m_mat.m_coop_use_spec	= c_coop_use_spec;

	(void)aclty_mk_default(c_type_elm, h_ctx);

	if(c_coop) {
		/** cooperative matrix is opaque: its memory size is 0. */
		TAR.m_alignof		= 0;
		TAR.m_sizeof.m_id	= 0;
		aclconst_specsz_set_wrd(&TAR.m_sizeof, 0);
		TAR.m_field0		|= ACLTY_FIELD0_NOPOD;
	} else {
		TAR.m_alignof		= aclty_getalign(COL_VEC, h_ctx);
		TAR.m_sizeof.m_id	= 0;
		TAR.m_sizeof.m_lit.m_wrd
			= aclty_getsize(COL_VEC, h_ctx).m_lit.m_wrd * c_num_cols;
	}

	if(c_coop) {
		const struct __ret ID = s_ret(h_ctx, &TAR);

		/** a cooperative matrix needs the Vulkan memory model: its load and
		 * store carry a Memory Operand, which the GLSL450 model does not
		 * define. the model is a module-wide setting, so it is the caller's
		 * to choose, not this type's to change. */
		ae2f_ifnezerr_strict(
				h_ctx->m_usrcfg.m_mdl_mem != SpvMemoryModelVulkan) {
			err_puts("[cxtp::mat] a cooperative matrix needs the Vulkan memory model");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
			return 0;
		}

		/** its load and store carry a Memory Operand, and the memory model
		 * that defines one is declared from SPIR-V 1.6 on. */
		ae2f_ifnezerr_strict(
				h_ctx->m_usrcfg.m_ver_spv < aclspv_ver_spv(1, 6)) {
			err_puts("[cxtp::mat] a cooperative matrix needs spir-v 1.6 or later");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
			return 0;
		}

		ae2f_ifezerr(ID.m_id)	return 0;
		unless(ID.m_isfirst)	return ID.m_id;

		ae2f_ifezerr(aclctx_add_capability_by_flag(
					h_ctx, SpvCapabilityCooperativeMatrixKHR))
			return 0;

		ae2f_ifezerr(aclctx_add_extension_by_flag(
					h_ctx, "SPV_KHR_cooperative_matrix"))
			return 0;

		/** OpTypeCooperativeMatrixKHR: the component is a type id, and the
		 * scope, the tile shape and the use are all IDS of 32-bit integer
		 * constants — not literals. */
		{
			aclspv_id_t ID_SCOPE;
			aclspv_id_t ID_ROWS;
			aclspv_id_t ID_COLS;
			aclspv_id_t ID_USE;

			ae2f_ifezerr(ID_SCOPE = s_coop_operand(
						c_coop_scope, c_coop_scope_spec, h_ctx))
				return 0;

			ae2f_ifezerr(ID_ROWS = aclval_cfg_by_enum(
						c_num_rows, h_ctx, ACLSPV_ID_I32))
				return 0;

			ae2f_ifezerr(ID_COLS = aclval_cfg_by_enum(
						c_num_cols, h_ctx, ACLSPV_ID_I32))
				return 0;

			ae2f_ifezerr(ID_USE = s_coop_operand(
						c_coop_use, c_coop_use_spec, h_ctx))
				return 0;

			ae2f_ifezerr(h_ctx->m_count.m_types = aclutil_emitx_7(
						&h_ctx->m_section.m_types
						, h_ctx->m_count.m_types
						, SpvOpTypeCooperativeMatrixKHR
						, aclty_type_id(ID.m_id, h_ctx)
						, aclty_type_id(c_type_elm, h_ctx)
						, ID_SCOPE
						, ID_ROWS
						, ID_COLS
						, ID_USE
						)) return 0;
		}

		return ID.m_id;
	}

	{
		/** the node identity carries the layout, the SPIR-V type does not:
		 * a matrix whose shape already has a type shares that type instead of
		 * declaring it twice. */
		const aclspv_id_t	SHARED	= s_find_shape(&TAR, h_ctx);
		struct __ret		ID;

		if(SHARED) {
			ID = s_ret_new(h_ctx, &TAR, SHARED, 1);
			ae2f_ifezerr(ID.m_id)	return 0;

			return ID.m_id;
		}

		ID = s_ret(h_ctx, &TAR);
		ae2f_ifezerr(ID.m_id)	return 0;
		unless(ID.m_isfirst)	return ID.m_id;

		ae2f_ifezerr(h_ctx->m_count.m_types = aclutil_emitx_4(
					&h_ctx->m_section.m_types
					, h_ctx->m_count.m_types
					, SpvOpTypeMatrix
					, aclty_type_id(ID.m_id, h_ctx)
					, aclty_type_id(COL_VEC, h_ctx)
					, c_num_cols
					)) return 0;

		dbg_prefix();
		dbg_call((void), (fprintf(stderr
						, "[cxtp] made a matrix [%u]\n"
						, ID.m_id)));

		return ID.m_id;
	}
}
