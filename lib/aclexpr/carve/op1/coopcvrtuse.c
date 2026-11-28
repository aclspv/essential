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

#include "./coopcvrtuse.h"

#include <aclexpr/carve/util.h>

#include <aclty.h>
#include <aclcur/common.h>
#include <aclcur/op.h>
#include <aclctx/err.h>

#include <aclutil/emitx.h>
#include <aclutil/capability.h>
#include <aclutil/extension.h>

#include <util/log.h>

/** the use values the extension names. */
enum {
	S_USE_A		= 0,
	S_USE_B		= 1,
	S_USE_ACC	= 2
};

/** the value of a use | scope operand, or 1 on failure.
 *
 * the type carries the number the annotation spelled. a specialization
 * constant has no value yet — only an id — and every rule below is about the
 * value, so it is refused rather than assumed.
 * */
static aclspv_bool_t s_operand_val(
		const aclspv_wrd_t		c_val,
		const aclspv_bool_t		c_spec,
		aclspv_wrd_t* ae2f_restrict	r_val,
		const h_aclspv_ctx_t		h_ctx
		) {
	if(c_spec) {
		err_puts("[carve1::coopcvrtuse] a specialization constant has no value to check here");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
		return 1;
	}

	*r_val = c_val;
	return 0;
}

/** 1 when the two components are interchangeable for a use conversion: equal,
 * or integer types that differ only in signedness (the extension's words). */
static aclspv_bool_t s_comp_ok(
		const aclspv_id_t		c_a,
		const aclspv_id_t		c_b,
		ae2f_unused const h_aclspv_ctx_t	h_ctx
		) {
	if(c_a == c_b)
		return 1;

	return (aclspv_bool_t)(aclty_is_sclr_int(c_a) && aclty_is_sclr_int(c_b)
			&& aclty_get_sclr_width(c_a) == aclty_get_sclr_width(c_b));
}

aclspv_bool_t aclexpr_carve1_coopcvrtuse(
		struct aclexpr_visit_data	ae2fcc_arg_sarr_restrict(rdwr_data, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_prv_idval, 1),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_prv_extra, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + 2),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_lst_extra, 1),
		ae2f_unused acltrl_t		ae2fcc_arg_sarr_restrict(r_ltrl, 1)
		) {
	const aclspv_id_t			TY_RES = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID];
	const aclspv_id_t			TY_ARG = rdwr_lst_extra[0].m_type_original;
	const aclspv_id_t			ARG = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END];
	const aclspv_bool_t			TRANSPOSE
		= (aclspv_bool_t)!!rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_SPECCONSTANTOP];
	const aclty_t* const ae2f_restrict	P_RES = aclty_find(TY_RES, CTX(rdwr_data));
	const aclty_t* const ae2f_restrict	P_ARG = aclty_find(TY_ARG, CTX(rdwr_data));
	aclspv_wrd_t				USE_RES;
	aclspv_wrd_t				USE_ARG;
	aclspv_wrd_t				SCOPE_RES;
	aclspv_wrd_t				SCOPE_ARG;
	aclspv_id_t				ID;

	unless(P_ARG && P_ARG->m_class == ACLTY_MAT && P_ARG->m_info.m_mat.m_coop) {
		err_puts("[carve1::coopcvrtuse] the operand is not a cooperative matrix");
		_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
		return ACLEXPR_CARVE_NO;
	}

	unless(P_RES && P_RES->m_class == ACLTY_MAT && P_RES->m_info.m_mat.m_coop) {
		err_puts("[carve1::coopcvrtuse] the declared result is not a cooperative matrix");
		_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
		return ACLEXPR_CARVE_NO;
	}

	unless(ARG) {
		err_puts("[carve1::coopcvrtuse] no operand value");
		return ACLEXPR_CARVE_NO;
	}

	/** the component: the same one, or an integer differing only in
	 * signedness. a conversion that changes more is `Op[F,S,U]Convert`. */
	unless(s_comp_ok(P_RES->m_info.m_mat.m_type, P_ARG->m_info.m_mat.m_type
				, CTX(rdwr_data))) {
		err_puts("[carve1::coopcvrtuse] the component types are not interchangeable");
		_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
		return ACLEXPR_CARVE_NO;
	}

	/** the scope has to match: a tile of a workgroup is not the same tile of
	 * a subgroup. */
	if(s_operand_val(P_RES->m_info.m_mat.m_coop_scope
				, P_RES->m_info.m_mat.m_coop_scope_spec
				, &SCOPE_RES, CTX(rdwr_data))
			|| s_operand_val(P_ARG->m_info.m_mat.m_coop_scope
				, P_ARG->m_info.m_mat.m_coop_scope_spec
				, &SCOPE_ARG, CTX(rdwr_data)))
		return ACLEXPR_CARVE_NO;

	unless(SCOPE_RES == SCOPE_ARG) {
		err_puts("[carve1::coopcvrtuse] the scopes differ");
		_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
		return ACLEXPR_CARVE_NO;
	}

	if(s_operand_val(P_RES->m_info.m_mat.m_coop_use
				, P_RES->m_info.m_mat.m_coop_use_spec
				, &USE_RES, CTX(rdwr_data))
			|| s_operand_val(P_ARG->m_info.m_mat.m_coop_use
				, P_ARG->m_info.m_mat.m_coop_use_spec
				, &USE_ARG, CTX(rdwr_data)))
		return ACLEXPR_CARVE_NO;

	/** the direction is fixed: an accumulator becomes A or B, and A or B
	 * becomes an accumulator. */
	if(USE_ARG == S_USE_ACC) {
		unless(USE_RES == S_USE_A || USE_RES == S_USE_B) {
			err_puts("[carve1::coopcvrtuse] an accumulator converts into A or B");
			_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
			return ACLEXPR_CARVE_NO;
		}
	}
	else {
		unless(USE_RES == S_USE_ACC) {
			err_puts("[carve1::coopcvrtuse] A | B converts into an accumulator");
			_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
			return ACLEXPR_CARVE_NO;
		}
	}

	/** the shape: equal, or mirrored when the instruction is decorated. */
	if(TRANSPOSE) {
		unless(USE_RES == S_USE_A || USE_RES == S_USE_B) {
			err_puts("[carve1::coopcvrtuse] a transposing conversion results in A or B");
			_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
			return ACLEXPR_CARVE_NO;
		}

		unless(USE_ARG == S_USE_ACC) {
			err_puts("[carve1::coopcvrtuse] a transposing conversion takes an accumulator");
			_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
			return ACLEXPR_CARVE_NO;
		}

		unless(P_RES->m_info.m_mat.m_num_rows == P_ARG->m_info.m_mat.m_num_cols
				&& P_RES->m_info.m_mat.m_num_cols == P_ARG->m_info.m_mat.m_num_rows) {
			err_puts("[carve1::coopcvrtuse] a transposing conversion mirrors the shape");
			_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
			return ACLEXPR_CARVE_NO;
		}
	}
	else {
		unless(P_RES->m_info.m_mat.m_num_rows == P_ARG->m_info.m_mat.m_num_rows
				&& P_RES->m_info.m_mat.m_num_cols == P_ARG->m_info.m_mat.m_num_cols) {
			err_puts("[carve1::coopcvrtuse] the shapes differ");
			_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
			return ACLEXPR_CARVE_NO;
		}
	}

	/** never folded: the same operand converts twice, once decorated. */
	ae2f_ifezerr(ID = aclcur_cfg_op1n(
				0
				, SpvOpCooperativeMatrixConvertUseEXT
				, TY_RES
				, ARG
				, CTX(rdwr_data))) {
		err_puts("[carve1::coopcvrtuse] the conversion could not be emitted");
		return ACLEXPR_CARVE_NO;
	}

	ae2f_ifezerr(aclutil_add_capability_by_flag(
				CTX(rdwr_data), SpvCapabilityCooperativeMatrixConversionsEXT))
		return ACLEXPR_CARVE_NO;

	ae2f_ifezerr(aclutil_add_extension_by_flag(
				CTX(rdwr_data), "SPV_EXT_cooperative_matrix_maintenance1"))
		return ACLEXPR_CARVE_NO;

	/** the extension decorates the INSTRUCTION: its result id carries the
	 * transpose flag. */
	if(TRANSPOSE) {
		ae2f_ifezerr(CTX(rdwr_data)->m_count.m_decorate = aclutil_emitx_3(
					&CTX(rdwr_data)->m_section.m_decorate
					, CTX(rdwr_data)->m_count.m_decorate
					, SpvOpDecorate
					, ID
					, SpvDecorationCooperativeMatrixTransposeEXT))
			return ACLEXPR_CARVE_NO;
	}

	*rdwr_prv_idval = ID;
	*rdwr_prv_extra = rdwr_lst_extra[0];
	rdwr_prv_extra->m_type_original = TY_RES;
	rdwr_prv_extra->m_mask_literal = 0;

	return ACLEXPR_CARVE_OK;
}
