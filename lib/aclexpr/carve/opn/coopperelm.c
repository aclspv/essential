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

#include "./coopperelm.h"

#include <aclexpr/carve/util.h>

#include <aclty.h>
#include <aclcur/common.h>
#include <aclcur/op.h>
#include <aclctx/err.h>

#include <aclutil/capability.h>
#include <aclutil/extension.h>
#include <aclutil/fnref.h>

#include <util/log.h>

/** the parameters `Func` always has: the row, the column, the element. */
enum {
	S_PERELM_NPARAM		= 3,
	S_PERELM_IDX		= 2
};

/** 1 when `f` has the shape the instruction fixes, and its extra parameters
 * line up with the pass-through operands.
 *
 * first two parameters 32-bit integers, third the component, result the
 * component. every further parameter is fed by one pass-through operand: a
 * cooperative matrix passes its ELEMENT, so its component must match the
 * parameter; anything else passes its whole value, so its type must.
 * */
static aclspv_bool_t s_fn_ok(
		const CXCursor			c_arg,
		const aclspv_id_t		c_comp,
		const aclspv_wrd_t		c_num_extra,
		const aclspv_id_t		c_extra_ty[],
		const h_aclspv_ctx_t		h_ctx
		) {
	const CXType	TY = clang_getCursorType(c_arg);
	const CXType	PT = TY.kind == CXType_Pointer
		? clang_getPointeeType(TY)
		: TY;
	aclspv_id_t	TY_T;
	aclspv_wrd_t	I;

	unless(PT.kind == CXType_FunctionProto) {
		err_puts("[carve::coopperelm] the function is not a function");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
		return 0;
	}

	if(clang_getNumArgTypes(PT) != (int)(S_PERELM_NPARAM + c_num_extra)) {
		err_puts("[carve::coopperelm] the function's parameters do not match the operands");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
		return 0;
	}

	/** the result is the element. */
	ae2f_ifezerr(TY_T = aclty_mk_by_cursor_default(
				c_arg
				, clang_getResultType(PT)
				, h_ctx))
		return 0;

	if(TY_T != c_comp) {
		err_puts("[carve::coopperelm] the function does not return the component type");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
		return 0;
	}

	/** the row and the column. */
	for(I = 0; I < 2; ++I) {
		ae2f_ifezerr(TY_T = aclty_mk_by_cursor_default(
					c_arg
					, clang_getArgType(PT, (unsigned)I)
					, h_ctx))
			return 0;

		unless(aclty_is_sclr_int(TY_T) && aclty_get_sclr_width(TY_T) == 32) {
			err_puts("[carve::coopperelm] the first two parameters are 32-bit integers");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
			return 0;
		}
	}

	/** the element. */
	ae2f_ifezerr(TY_T = aclty_mk_by_cursor_default(
				c_arg
				, clang_getArgType(PT, (aclspv_wrd_t)S_PERELM_IDX)
				, h_ctx))
		return 0;

	if(TY_T != c_comp) {
		err_puts("[carve::coopperelm] the third parameter is not the component type");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
		return 0;
	}

	/** the pass-through parameters, in order. */
	for(I = 0; I < c_num_extra; ++I) {
		const aclty_t* ae2f_restrict P_E
			= aclty_find(c_extra_ty[I], h_ctx);
		aclspv_id_t WANT = c_extra_ty[I];

		/** a cooperative matrix passes its element: the parameter is the
		 * COMPONENT. */
		if(P_E && P_E->m_class == ACLTY_MAT && P_E->m_info.m_mat.m_coop)
			WANT = P_E->m_info.m_mat.m_type;

		ae2f_ifezerr(TY_T = aclty_mk_by_cursor_default(
					c_arg
					, clang_getArgType(PT, (unsigned)(S_PERELM_NPARAM + I))
					, h_ctx))
			return 0;

		if(TY_T != WANT) {
			err_puts("[carve::coopperelm] a pass-through operand does not match its parameter");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
			return 0;
		}
	}

	return 1;
}

aclspv_bool_t aclexpr_carve_opn_coopperelm(
		struct aclexpr_visit_data	ae2fcc_arg_sarr_restrict(rdwr_data, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_prv_idval, 1),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_prv_extra, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + 2),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_lst_extra, 2),
		ae2f_unused acltrl_t		ae2fcc_arg_sarr_restrict(r_ltrl, 1)
		) {
	aclspv_id_t				OPS[__ACLSPV_MAX_OPRND];
	unsigned char				IS_VAL[__ACLSPV_MAX_OPRND];
	aclspv_id_t				EXTRA_TY[__ACLSPV_MAX_OPRND];
	const aclspv_wrd_t			NUM_VAL
		= rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_NUMOPRND];
	const aclspv_wrd_t			NUM_EXTRA = NUM_VAL - 1u;
	aclspv_wrd_t				i;
	const aclspv_id_t			TY_RES = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID];
	const aclspv_id_t			TY_MAT = rdwr_lst_extra[0].m_type_original;
	const aclspv_id_t			MAT = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END];
	const aclspv_id_t			ID_FN = aclutil_fnref_id(
			rdwr_lst_extra[NUM_VAL].m_cursor, CTX(rdwr_data));
	const aclty_t* const ae2f_restrict	P_MAT = aclty_find(TY_MAT, CTX(rdwr_data));
	aclspv_id_t				ID;

	unless(NUM_VAL && NUM_VAL <= __ACLSPV_MAX_OPRND / 2u) {
		err_puts("[carve::coopperelm] too many pass-through operands");
		return ACLEXPR_CARVE_NO;
	}

	unless(P_MAT && P_MAT->m_class == ACLTY_MAT && P_MAT->m_info.m_mat.m_coop) {
		err_puts("[carve::coopperelm] the operand is not a cooperative matrix");
		_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
		return ACLEXPR_CARVE_NO;
	}

	/** the result MATCHES the operand: a per-element op walks the matrix, it
	 * does not reshape it. */
	unless(TY_RES == TY_MAT) {
		err_puts("[carve::coopperelm] the declared result is not the operand's type");
		_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
		return ACLEXPR_CARVE_NO;
	}

	unless(ID_FN) {
		return ACLEXPR_CARVE_NO;
	}

	for(i = 0; i < NUM_EXTRA; ++i)
		EXTRA_TY[i] = rdwr_lst_extra[1u + i].m_type_original;

	unless(s_fn_ok(
				rdwr_lst_extra[NUM_VAL].m_cursor
				, P_MAT->m_info.m_mat.m_type
				, NUM_EXTRA
				, EXTRA_TY
				, CTX(rdwr_data)))
		return ACLEXPR_CARVE_NO;

	unless(MAT) {
		err_puts("[carve::coopperelm] no operand value");
		return ACLEXPR_CARVE_NO;
	}

	/** [result type][result][matrix][function][pass-through...]: the matrix
	 * and the pass-through operands are values, the function is an id. */
	OPS[0] = MAT;
	IS_VAL[0] = 1;

	OPS[1] = ID_FN;
	IS_VAL[1] = 0;

	for(i = 1; i < NUM_VAL; ++i) {
		OPS[i + 1u] = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + i];
		IS_VAL[i + 1u] = 1;
	}

	ae2f_ifezerr(ID = aclcur_cfg_opxv(
				0
				, SpvOpCooperativeMatrixPerElementOpEXT
				, TY_RES
				, OPS
				, NUM_VAL + 1u
				, IS_VAL
				, CTX(rdwr_data))) {
		err_puts("[carve::coopperelm] the per-element op could not be emitted");
		return ACLEXPR_CARVE_NO;
	}

	ae2f_ifezerr(aclutil_add_capability_by_flag(
				CTX(rdwr_data), SpvCapabilityCooperativeMatrixPerElementOperationsEXT))
		return ACLEXPR_CARVE_NO;

	ae2f_ifezerr(aclutil_add_extension_by_flag(
				CTX(rdwr_data), "SPV_EXT_cooperative_matrix_maintenance1"))
		return ACLEXPR_CARVE_NO;

	*rdwr_prv_idval = ID;
	*rdwr_prv_extra = rdwr_lst_extra[0];
	rdwr_prv_extra->m_type_original = TY_RES;
	rdwr_prv_extra->m_mask_literal = 0;

	return ACLEXPR_CARVE_OK;
}
