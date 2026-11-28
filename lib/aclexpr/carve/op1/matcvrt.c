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

#include "./matcvrt.h"

#include <aclexpr/carve/util.h>
#include <aclty.h>
#include <aclctx/err.h>

#include <aclexpr/carve/cooprule.h>

#include <aclutil/capability.h>
#include <aclutil/extension.h>
#include <aclutil/emitx.h>

#include <util/log.h>

/** the opcode a component conversion names, or 0.
 *
 * the component may change only within its kind: a float converts with
 * `OpFConvert`, an integer with `OpSConvert` or `OpUConvert` by the RESULT's
 * signedness. crossing the kinds is what `OpConvert*To*` are for, and they are
 * not part of this relaxation.
 * */
static aclspv_wrd_t s_convert_op(
		const aclspv_id_t		c_src_comp,
		const aclspv_id_t		c_dst_comp
		) {
	const aclspv_bool_t SRC_FLT = aclty_is_sclr_flt(c_src_comp);
	const aclspv_bool_t DST_FLT = aclty_is_sclr_flt(c_dst_comp);

	if(SRC_FLT && DST_FLT)
		return (aclspv_wrd_t)SpvOpFConvert;

	unless(!SRC_FLT && !DST_FLT
			&& aclty_is_sclr_int(c_src_comp)
			&& aclty_is_sclr_int(c_dst_comp))
		return 0;

	/** `OpSConvert` | `OpUConvert` change the BIT WIDTH as well: a signedness
	 * change alone has no instruction here — `OpBitcast` would carry it, and
	 * this extension does not relax that one — so it is not a conversion this
	 * call may spell. */
	unless(aclty_get_sclr_width(c_src_comp) != aclty_get_sclr_width(c_dst_comp))
		return 0;

	return (aclspv_wrd_t)(aclty_is_sclr_signed(c_dst_comp)
			? SpvOpSConvert
			: SpvOpUConvert);
}

/** 1 when the two cooperative matrices may convert at all — the scope, the use
 * direction and the shape — and the opcode that converts them.
 *
 * `SPV_EXT_cooperative_matrix_maintenance1` relaxes the conversion between two
 * cooperative matrices, and only that: an ordinary matrix still has one type.
 * */
static aclspv_bool_t s_relaxed(
		const aclty_t* const ae2f_restrict	P_S,
		const aclty_t* const ae2f_restrict	P_D,
		const aclspv_bool_t			c_transpose,
		aclspv_wrd_t* ae2f_restrict		r_op,
		const h_aclspv_ctx_t			h_ctx
		) {
	const aclspv_wrd_t USE_S = P_S->m_info.m_mat.m_coop_use;
	const aclspv_wrd_t USE_D = P_D->m_info.m_mat.m_coop_use;
	const aclspv_bool_t USE_KNOWN = aclcarve_coop_both_known(
			P_S->m_info.m_mat.m_coop_use_spec
			, P_D->m_info.m_mat.m_coop_use_spec);

	/** the scope: a specialization constant settles it only against itself,
	 * see `cooprule.h`. */
	unless(aclcarve_coop_eq(
				P_S->m_info.m_mat.m_coop_scope_spec
				, P_S->m_info.m_mat.m_coop_scope
				, P_D->m_info.m_mat.m_coop_scope_spec
				, P_D->m_info.m_mat.m_coop_scope
				, "scopes", h_ctx))
		return 0;

	/** the SHAPE does not depend on the use: it is decided here either way. */
	unless(c_transpose
			? (P_D->m_info.m_mat.m_num_rows == P_S->m_info.m_mat.m_num_cols
				&& P_D->m_info.m_mat.m_num_cols == P_S->m_info.m_mat.m_num_rows)
			: (P_D->m_info.m_mat.m_num_rows == P_S->m_info.m_mat.m_num_rows
				&& P_D->m_info.m_mat.m_num_cols == P_S->m_info.m_mat.m_num_cols)) {
		err_puts(c_transpose
				? "[carve1::matcvrt] a transposing conversion mirrors the shape"
				: "[carve1::matcvrt] the shapes differ");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
		return 0;
	}

	/** the USE is a "must differ" rule. when the values are unknown the gate
	 * decides whether the caller takes the responsibility, and then the
	 * direction and transpose rules — which are about the values — do not
	 * apply. */
	if(!USE_KNOWN) {
		unless(aclcarve_coop_ne(
					P_S->m_info.m_mat.m_coop_use_spec, USE_S
					, P_D->m_info.m_mat.m_coop_use_spec, USE_D
					, "uses", h_ctx))
			return 0;

		goto LBL_EMIT;
	}

	/** the direction: an accumulator converts into A or B, and the reverse. */
	if(USE_S == 2) {
		unless(USE_D == 0 || USE_D == 1) {
			err_puts("[carve1::matcvrt] an accumulator converts into A or B");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
			return 0;
		}
	}
	else unless(USE_D == 2) {
		err_puts("[carve1::matcvrt] A | B converts into an accumulator");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
		return 0;
	}

	/** a mirroring conversion takes an accumulator and produces A or B. */
	if(c_transpose) {
		unless(USE_D == 0 || USE_D == 1) {
			err_puts("[carve1::matcvrt] a transposing conversion results in A or B");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
			return 0;
		}

		unless(USE_S == 2) {
			err_puts("[carve1::matcvrt] a transposing conversion takes an accumulator");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
			return 0;
		}
	}

LBL_EMIT:

	ae2f_ifezerr(*r_op = s_convert_op(
				P_S->m_info.m_mat.m_type
				, P_D->m_info.m_mat.m_type)) {
		err_puts("[carve1::matcvrt] the component conversion crosses a kind");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
		return 0;
	}

	return 1;
}

aclspv_bool_t aclexpr_carve1_matcvrt(
		struct aclexpr_visit_data	ae2fcc_arg_sarr_restrict(rdwr_data, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_prv_idval, 1),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_prv_extra, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + 2),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_lst_extra, 1),
		ae2f_unused acltrl_t		ae2fcc_arg_sarr_restrict(r_ltrl, 1)
		) {
	const aclspv_id_t			TY_DST = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID];
	const aclspv_id_t			TY_SRC = rdwr_lst_extra[0].m_type_original;
	const aclspv_id_t			X = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END];
	const aclty_t* const ae2f_restrict	P_DST = aclty_find(TY_DST, CTX(rdwr_data));
	const aclty_t* const ae2f_restrict	P_SRC = aclty_find(TY_SRC, CTX(rdwr_data));
	const aclspv_bool_t			TRANSPOSE
		= (aclspv_bool_t)!!rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_SPECCONSTANTOP];

	unless(P_DST && P_DST->m_class == ACLTY_MAT) {
		err_puts("[carve1::matcvrt] the call's result is not a matrix");
		_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
		return ACLEXPR_CARVE_NO;
	}

	unless(P_SRC && P_SRC->m_class == ACLTY_MAT) {
		err_puts("[carve1::matcvrt] the operand is not a matrix");
		_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
		return ACLEXPR_CARVE_NO;
	}

	unless(X) {
		err_puts("[carve1::matcvrt] no operand value");
		_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
		return ACLEXPR_CARVE_NO;
	}

	/** two ids for one type: the conversion re-types and emits nothing — the
	 * type layer collapses every c spelling of one SPIR-V type into one id. */
	if(TY_SRC != TY_DST) {
		aclspv_wrd_t OP;

		/** `SPV_EXT_cooperative_matrix_maintenance1` relaxes the conversion
		 * between TWO cooperative matrices: the component may change (that is
		 * what Op[F,S,U]Convert name) and, with it, the USE. nothing else is
		 * relaxed — an ordinary matrix still has one type. */
		unless(P_SRC->m_info.m_mat.m_coop && P_DST->m_info.m_mat.m_coop) {
			err_puts("[carve1::matcvrt] the two matrices are not the same type");
			_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
			return ACLEXPR_CARVE_NO;
		}

		unless(s_relaxed(P_SRC, P_DST, TRANSPOSE, &OP, CTX(rdwr_data)))
			return ACLEXPR_CARVE_NO;

		/** never folded: the same operand converts twice, once decorated. */
		ae2f_ifezerr(*rdwr_prv_idval = aclcur_cfg_op1n(
					0
					, (enum SpvOp_)OP
					, TY_DST
					, X
					, CTX(rdwr_data)))
			return ACLEXPR_CARVE_NO;

		ae2f_ifezerr(aclutil_add_capability_by_flag(
					CTX(rdwr_data), SpvCapabilityCooperativeMatrixConversionsEXT))
			return ACLEXPR_CARVE_NO;

		ae2f_ifezerr(aclutil_add_extension_by_flag(
					CTX(rdwr_data), "SPV_EXT_cooperative_matrix_maintenance1"))
			return ACLEXPR_CARVE_NO;

		if(TRANSPOSE) {
			ae2f_ifezerr(CTX(rdwr_data)->m_count.m_decorate = aclutil_emitx_3(
						&CTX(rdwr_data)->m_section.m_decorate
						, CTX(rdwr_data)->m_count.m_decorate
						, SpvOpDecorate
						, *rdwr_prv_idval
						, SpvDecorationCooperativeMatrixTransposeEXT))
				return ACLEXPR_CARVE_NO;
		}

		*rdwr_prv_extra = rdwr_lst_extra[0];
		rdwr_prv_extra->m_type_original = TY_DST;
		rdwr_prv_extra->m_mask_literal = 0;

		return ACLEXPR_CARVE_OK;
	}

	*rdwr_prv_idval = X;
	*rdwr_prv_extra = rdwr_lst_extra[0];
	rdwr_prv_extra->m_type_original = TY_DST;
	rdwr_prv_extra->m_mask_literal = 0;

	return ACLEXPR_CARVE_OK;
}
