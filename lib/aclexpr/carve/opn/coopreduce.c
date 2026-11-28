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

#include "./coopreduce.h"

#include <aclexpr/carve/util.h>

#include <aclty.h>
#include <aclcur/common.h>
#include <aclcur/op.h>
#include <aclctx/err.h>

#include <aclexpr/carve/cooprule.h>

#include <aclutil/capability.h>
#include <aclutil/extension.h>
#include <aclutil/fnref.h>

#include <util/log.h>

/** the reduce modes the extension names. */
enum {
	S_REDUCE_ROW	= 0x1,
	S_REDUCE_COL	= 0x2,
	S_REDUCE_2X2	= 0x4
};

/** the use an accumulator has. */
#define	S_USE_ACC	2

/** the component type the combiner must take and return, or 0.
 *
 * `CombineFunc` is an `OpFunction` with two parameters whose types and result
 * type all match the matrix's component type. c spells it as a function
 * pointer in the declaration, so the POINTEE is what is checked here. */
static aclspv_bool_t s_combine_ok(
		const CXCursor			c_arg,
		const aclspv_id_t		c_comp,
		const h_aclspv_ctx_t		h_ctx
		) {
	const CXType	TY = clang_getCursorType(c_arg);
	const CXType	PT = TY.kind == CXType_Pointer
		? clang_getPointeeType(TY)
		: TY;
	aclspv_wrd_t	NUM = 0;
	aclspv_wrd_t	I;
	aclspv_id_t	TY_RET;

	unless(PT.kind == CXType_FunctionProto) {
		err_puts("[carve::coopreduce] the combiner is not a function");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
		return 0;
	}

	ae2f_ifezerr(TY_RET = aclty_mk_by_cursor_default(
				c_arg
				, clang_getResultType(PT)
				, h_ctx))
		return 0;

	if(TY_RET != c_comp) {
		err_puts("[carve::coopreduce] the combiner does not return the component type");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
		return 0;
	}

	{
		const int N = clang_getNumArgTypes(PT);

		if(N != 2) {
			err_puts("[carve::coopreduce] the combiner takes two parameters");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
			return 0;
		}

		NUM = (aclspv_wrd_t)N;
	}

	for(I = 0; I < NUM; ++I) {
		const CXType A = clang_getArgType(PT, (unsigned)I);
		aclspv_id_t T;

		ae2f_ifezerr(T = aclty_mk_by_cursor_default(c_arg, A, h_ctx))
			return 0;

		if(T != c_comp) {
			err_puts("[carve::coopreduce] the combiner takes something other than the component type");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
			return 0;
		}
	}

	return 1;
}

aclspv_bool_t aclexpr_carve_opn_coopreduce(
		struct aclexpr_visit_data	ae2fcc_arg_sarr_restrict(rdwr_data, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_prv_idval, 1),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_prv_extra, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + 2),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_lst_extra, 2),
		ae2f_unused acltrl_t		ae2fcc_arg_sarr_restrict(r_ltrl, 1)
		) {
	aclexpr_opbincfg_extra* ae2f_restrict XTRA
		= (aclexpr_opbincfg_extra*)(void*)
		&rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + 1];
	const aclspv_id_t			TY_RES = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID];
	const aclspv_id_t			TY_MAT = rdwr_lst_extra[0].m_type_original;
	const aclspv_id_t			MAT = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END];
	const aclspv_wrd_t			MODE = XTRA[1].m_literal.m_wrd;
	const aclspv_id_t			TY_ID_FN = aclutil_fnref_id(
			XTRA[1].m_cursor, CTX(rdwr_data));
	const aclty_t* const ae2f_restrict	P_RES = aclty_find(TY_RES, CTX(rdwr_data));
	const aclty_t* const ae2f_restrict	P_MAT = aclty_find(TY_MAT, CTX(rdwr_data));
	aclspv_wrd_t				OPS[4];
	aclspv_id_t				ID;

	unless(P_MAT && P_MAT->m_class == ACLTY_MAT && P_MAT->m_info.m_mat.m_coop) {
		err_puts("[carve::coopreduce] the operand is not a cooperative matrix");
		_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
		return ACLEXPR_CARVE_NO;
	}

	unless(P_RES && P_RES->m_class == ACLTY_MAT && P_RES->m_info.m_mat.m_coop) {
		err_puts("[carve::coopreduce] the declared result is not a cooperative matrix");
		_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
		return ACLEXPR_CARVE_NO;
	}

	unless(TY_ID_FN) {
		return ACLEXPR_CARVE_NO;
	}

	/** the same component, and a scope the pair can settle: a specialization
	 * constant settles it only against itself, see `cooprule.h`. */
	unless(P_MAT->m_info.m_mat.m_type == P_RES->m_info.m_mat.m_type) {
		err_puts("[carve::coopreduce] the components differ");
		_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
		return ACLEXPR_CARVE_NO;
	}

	unless(aclcarve_coop_eq(
				P_MAT->m_info.m_mat.m_coop_scope_spec
				, P_MAT->m_info.m_mat.m_coop_scope
				, P_RES->m_info.m_mat.m_coop_scope_spec
				, P_RES->m_info.m_mat.m_coop_scope
				, "scopes", CTX(rdwr_data)))
		return ACLEXPR_CARVE_NO;

	/** a reduction runs over accumulators. when the use is unknown the pair
	 * has to be the same spec constant, and whether it specializes to an
	 * accumulator is the caller's to keep. */
	if(aclcarve_coop_both_known(
				P_MAT->m_info.m_mat.m_coop_use_spec
				, P_RES->m_info.m_mat.m_coop_use_spec)) {
		unless(P_MAT->m_info.m_mat.m_coop_use == S_USE_ACC
				&& P_RES->m_info.m_mat.m_coop_use == S_USE_ACC) {
			err_puts("[carve::coopreduce] a reduction is over accumulators");
			_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
			return ACLEXPR_CARVE_NO;
		}
	}
	else unless(aclcarve_coop_eq(
				P_MAT->m_info.m_mat.m_coop_use_spec
				, P_MAT->m_info.m_mat.m_coop_use
				, P_RES->m_info.m_mat.m_coop_use_spec
				, P_RES->m_info.m_mat.m_coop_use
				, "uses", CTX(rdwr_data)))
		return ACLEXPR_CARVE_NO;

	/** the mask: 2x2 stands alone; row | column is the whole matrix. */
	unless(MODE == S_REDUCE_2X2
			|| MODE == S_REDUCE_ROW
			|| MODE == S_REDUCE_COL
			|| MODE == (S_REDUCE_ROW | S_REDUCE_COL)) {
		err_puts("[carve::coopreduce] 2x2 cannot be combined with row | column");
		_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
		return ACLEXPR_CARVE_NO;
	}

	/** the shape follows the mask. */
	if(MODE == S_REDUCE_2X2) {
		unless(P_RES->m_info.m_mat.m_num_rows * 2u == P_MAT->m_info.m_mat.m_num_rows
				&& P_RES->m_info.m_mat.m_num_cols * 2u == P_MAT->m_info.m_mat.m_num_cols) {
			err_puts("[carve::coopreduce] a 2x2 reduction halves both sides");
			_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
			return ACLEXPR_CARVE_NO;
		}
	}
	else {
		if(MODE & S_REDUCE_ROW) {
			unless(P_RES->m_info.m_mat.m_num_rows == P_MAT->m_info.m_mat.m_num_rows) {
				err_puts("[carve::coopreduce] a row reduction keeps the rows");
				_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
				return ACLEXPR_CARVE_NO;
			}
		}

		if(MODE & S_REDUCE_COL) {
			unless(P_RES->m_info.m_mat.m_num_cols == P_MAT->m_info.m_mat.m_num_cols) {
				err_puts("[carve::coopreduce] a column reduction keeps the columns");
				_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
				return ACLEXPR_CARVE_NO;
			}
		}
	}

	unless(s_combine_ok(
				XTRA[1].m_cursor
				, P_MAT->m_info.m_mat.m_type
				, CTX(rdwr_data)))
		return ACLEXPR_CARVE_NO;

	unless(MAT) {
		err_puts("[carve::coopreduce] no operand value");
		return ACLEXPR_CARVE_NO;
	}

	/** [result type][result][matrix][reduce literal][combiner][extra operands] */
	OPS[0] = MAT;
	OPS[1] = MODE;
	OPS[2] = TY_ID_FN;

	/** the mode is a LITERAL and the combiner an id: only the matrix is a
	 * value operand, so the tail is emitted verbatim. */
	ae2f_ifezerr(ID = aclcur_cfg_opxr(
				0
				, SpvOpCooperativeMatrixReduceEXT
				, TY_RES
				, OPS
				, 3
				, 1
				, CTX(rdwr_data))) {
		err_puts("[carve::coopreduce] the reduction could not be emitted");
		return ACLEXPR_CARVE_NO;
	}

	ae2f_ifezerr(aclutil_add_capability_by_flag(
				CTX(rdwr_data), SpvCapabilityCooperativeMatrixReductionsEXT))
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
