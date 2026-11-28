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

#include "./matadd.h"

#include <aclexpr/carve/util.h>

#include <aclty.h>
#include <aclcur/common.h>
#include <aclcur/op.h>
#include <aclctx/err.h>

#include <util/log.h>

/** the column cap for the per-column sum: spir-v's own matrix width limit. */
#define	ACLSPV_MAT_ADD_MAXCOL		4

/** the arithmetic opcode for a matrix scale: sum or difference. */
static aclspv_wrd_t s_matadd_op(
		const aclspv_wrd_t	c_code
		) {
	return (aclspv_wrd_t)(c_code == ACLEXPR_OP2_MATSUB
			? SpvOpFSub
			: SpvOpFAdd);
}

/** 1 when `c` is a matrix the arithmetic accepts.
 *
 * a cooperative matrix is a DIFFERENT spir-v type with a scope and a use: its
 * sum is not an ordinary `OpFAdd` of two `OpTypeMatrix`, and mixing the two
 * would name a result type that is neither.
 * */
static aclspv_bool_t s_mat_ok(
		const aclty_t* const ae2f_restrict	P,
		const h_aclspv_ctx_t			h_ctx
		) {
	unless(P && P->m_class == ACLTY_MAT) {
		err_puts("[carve2::matadd] the operand is not a matrix");
		return 0;
	}

	if(P->m_info.m_mat.m_coop) {
		err_puts("[carve2::matadd] a cooperative matrix is not summed here");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
		return 0;
	}

	unless(aclty_is_sclr_flt(P->m_info.m_mat.m_type)) {
		err_puts("[carve2::matadd] a matrix component must be a float");
		return 0;
	}

	return 1;
}

aclspv_bool_t aclexpr_carve2_matadd(
		struct aclexpr_visit_data	ae2fcc_arg_sarr_restrict(rdwr_data, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_prv_idval, 1),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_prv_extra, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + 2),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_lst_extra, 2),
		ae2f_unused acltrl_t		ae2fcc_arg_sarr_restrict(r_ltrl, 1)
		) {
	const aclspv_id_t			TY_A = rdwr_lst_extra[0].m_type_original;
	const aclspv_id_t			TY_B = rdwr_lst_extra[1].m_type_original;
	const aclty_t* const ae2f_restrict	P_A = aclty_find(TY_A, CTX(rdwr_data));
	const aclty_t* const ae2f_restrict	P_B = aclty_find(TY_B, CTX(rdwr_data));
	const aclspv_wrd_t			OP = s_matadd_op(
			rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_OPCODE]);
	aclspv_id_t				TY_COL = 0;
	aclspv_id_t				ID;

	unless(s_mat_ok(P_A, CTX(rdwr_data)) && s_mat_ok(P_B, CTX(rdwr_data))) {
		_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
		return ACLEXPR_CARVE_NO;
	}

	/** the same matrix type and no coercion: a sum of different shapes has
	 * no shape, and a sum of different components has no operand type. */
	unless(TY_A == TY_B) {
		err_puts("[carve2::matadd] the operands are not the same matrix type");
		_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
		return ACLEXPR_CARVE_NO;
	}

	/** spir-v admits no matrix as an arithmetic RESULT: `OpFAdd` takes a
	 * scalar or a vector. the sum of two matrices is therefore built column by
	 * column — each column is a vector add, and the matrix is constructed from
	 * them. */
	{
		aclspv_id_t	COLS[ACLSPV_MAT_ADD_MAXCOL];
		aclspv_wrd_t	J;
		const aclspv_wrd_t NCOL = P_A->m_info.m_mat.m_num_cols;

		unless(NCOL && NCOL <= ACLSPV_MAT_ADD_MAXCOL) {
			err_puts("[carve2::matadd] the matrix has too many columns");
			_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
			return ACLEXPR_CARVE_NO;
		}

		ae2f_ifezerr(TY_COL = aclty_mk_vec(
					P_A->m_info.m_mat.m_type
					, P_A->m_info.m_mat.m_num_rows
					, CTX(rdwr_data)))
			return ACLEXPR_CARVE_NO;

		for(J = 0; J < NCOL; ++J) {
			aclspv_id_t CA;
			aclspv_id_t CB;

			ae2f_ifezerr(CA = aclcur_cfg_op1i(
						0
						, SpvOpCompositeExtract
						, TY_COL
						, rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END]
						, J
						, CTX(rdwr_data)))
				return ACLEXPR_CARVE_NO;

			ae2f_ifezerr(CB = aclcur_cfg_op1i(
						0
						, SpvOpCompositeExtract
						, TY_COL
						, rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + 1]
						, J
						, CTX(rdwr_data)))
				return ACLEXPR_CARVE_NO;

			ae2f_ifezerr(COLS[J] = aclcur_cfg_op2(
						0
						, (enum SpvOp_)OP
						, TY_COL
						, CA
						, CB
						, CTX(rdwr_data)))
				return ACLEXPR_CARVE_NO;
		}

		ae2f_ifezerr(ID = aclcur_cfg_opx(
					0
					, SpvOpCompositeConstruct
					, TY_A
					, COLS
					, NCOL
					, CTX(rdwr_data))) {
			err_puts("[carve2::matadd] the sum could not be emitted");
			return ACLEXPR_CARVE_NO;
		}
	}

	rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID]	= TY_A;
	rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_OPCODE]	= OP;

	*rdwr_prv_idval = ID;
	*rdwr_prv_extra = rdwr_lst_extra[0];
	rdwr_prv_extra->m_type_original = TY_A;
	rdwr_prv_extra->m_mask_literal = 0;

	return ACLEXPR_CARVE_OK;
}
