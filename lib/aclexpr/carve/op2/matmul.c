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

#include "./matmul.h"

#include <aclexpr/carve/util.h>

#include <aclty.h>
#include <aclcur/common.h>
#include <aclcur/op.h>
#include <aclctx/err.h>

#include <util/log.h>

/** the product of two matrices: (r x c) * (c x k) -> (r x k). */
static aclspv_bool_t s_mm(
		const aclty_t* const ae2f_restrict A,
		const aclty_t* const ae2f_restrict B,
		aclspv_wrd_t* ae2f_restrict	r_op,
		aclspv_id_t* ae2f_restrict	r_ty,
		h_aclspv_ctx_t			h_ctx
		) {
	if(A->m_info.m_mat.m_type != B->m_info.m_mat.m_type) {
		err_puts("[carve2::matmul] matrix component types differ");
		return 0;
	}

	if(A->m_info.m_mat.m_num_cols != B->m_info.m_mat.m_num_rows) {
		err_puts("[carve2::matmul] matrix sizes do not agree");
		return 0;
	}

	*r_op = (aclspv_wrd_t)SpvOpMatrixTimesMatrix;
	*r_ty = aclty_mk_mat(
			A->m_info.m_mat.m_type
			, A->m_info.m_mat.m_num_rows
			, B->m_info.m_mat.m_num_cols
			, 0
			, 0
			, 0
			, 0
			, 0
			, h_ctx);

	return 0 != *r_ty;
}

/** matrix (r x c) times a vector of c components -> a vector of r. */
static aclspv_bool_t s_mv(
		const aclty_t* const ae2f_restrict A,
		const aclty_t* const ae2f_restrict B,
		aclspv_wrd_t* ae2f_restrict	r_op,
		aclspv_id_t* ae2f_restrict	r_ty,
		h_aclspv_ctx_t			h_ctx
		) {
	if(A->m_info.m_mat.m_type != B->m_info.m_vec.m_type) {
		err_puts("[carve2::matmul] matrix and vector component types differ");
		return 0;
	}

	if(A->m_info.m_mat.m_num_cols != B->m_info.m_vec.m_num) {
		err_puts("[carve2::matmul] matrix columns and vector width do not agree");
		return 0;
	}

	*r_op = (aclspv_wrd_t)SpvOpMatrixTimesVector;
	*r_ty = aclty_mk_vec(
			A->m_info.m_mat.m_type
			, A->m_info.m_mat.m_num_rows
			, h_ctx);

	return 0 != *r_ty;
}

/** a vector of r components times a matrix (r x c) -> a vector of c. */
static aclspv_bool_t s_vm(
		const aclty_t* const ae2f_restrict A,
		const aclty_t* const ae2f_restrict B,
		aclspv_wrd_t* ae2f_restrict	r_op,
		aclspv_id_t* ae2f_restrict	r_ty,
		h_aclspv_ctx_t			h_ctx
		) {
	if(A->m_info.m_vec.m_type != B->m_info.m_mat.m_type) {
		err_puts("[carve2::matmul] vector and matrix component types differ");
		return 0;
	}

	if(A->m_info.m_vec.m_num != B->m_info.m_mat.m_num_rows) {
		err_puts("[carve2::matmul] vector width and matrix rows do not agree");
		return 0;
	}

	*r_op = (aclspv_wrd_t)SpvOpVectorTimesMatrix;
	*r_ty = aclty_mk_vec(
			B->m_info.m_mat.m_type
			, B->m_info.m_mat.m_num_cols
			, h_ctx);

	return 0 != *r_ty;
}

/** 1 when `c` is an ordinary matrix of a float component.
 *
 * a cooperative matrix is NOT one: its type is opaque and its product is
 * `OpCooperativeMatrixMulAddKHR` with its own operands, so the plain products
 * below would silently build an `OpTypeMatrix` result out of an opaque operand.
 * */
static aclspv_bool_t s_is_mat_ok(
		const aclty_t* const ae2f_restrict	P,
		const h_aclspv_ctx_t			h_ctx
		) {
	if(!P || P->m_class != ACLTY_MAT)
		return 0;

	if(P->m_info.m_mat.m_coop) {
		err_puts("[carve2::matmul] a cooperative matrix has no plain product");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
		return 0;
	}

	if(!aclty_is_sclr_flt(P->m_info.m_mat.m_type)) {
		err_puts("[carve2::matmul] a matrix component must be a float");
		return 0;
	}

	return 1;
}

aclspv_bool_t aclexpr_carve2_matmul(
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
	aclspv_wrd_t				OP = 0;
	aclspv_id_t				TY_RES = 0;
	aclspv_id_t				ID;

	/** a cooperative matrix is a different SPIR-V type: multiplying one is
	 * `OpCooperativeMatrixMulAddKHR`, not `OpMatrixTimes*`, and the scope and
	 * tile rules that instruction carries are not this call's. */
	if((P_A && P_A->m_class == ACLTY_MAT && P_A->m_info.m_mat.m_coop)
			|| (P_B && P_B->m_class == ACLTY_MAT && P_B->m_info.m_mat.m_coop)) {
		err_puts("[carve2::matmul] a cooperative matrix is not multiplied by this call");
		_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
		return ACLEXPR_CARVE_NO;
	}

	if(P_A && P_B) {
		if(s_is_mat_ok(P_A, CTX(rdwr_data)) && s_is_mat_ok(P_B, CTX(rdwr_data))) {
			if(!s_mm(P_A, P_B, &OP, &TY_RES, CTX(rdwr_data)))
				return ACLEXPR_CARVE_NO;
		} else if(s_is_mat_ok(P_A, CTX(rdwr_data)) && P_B->m_class == ACLTY_VEC) {
			if(!s_mv(P_A, P_B, &OP, &TY_RES, CTX(rdwr_data)))
				return ACLEXPR_CARVE_NO;
		} else if(P_A->m_class == ACLTY_VEC && s_is_mat_ok(P_B, CTX(rdwr_data))) {
			if(!s_vm(P_A, P_B, &OP, &TY_RES, CTX(rdwr_data)))
				return ACLEXPR_CARVE_NO;
		} else {
			err_puts("[carve2::matmul] the operands are not a matrix product pair");
			return ACLEXPR_CARVE_NO;
		}
	} else {
		err_puts("[carve2::matmul] the operand types are not composite");
		return ACLEXPR_CARVE_NO;
	}

	rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID] = TY_RES;
	rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_OPCODE] = OP;

	ae2f_ifezerr(ID = aclcur_cfg_op2(
				0
				, (enum SpvOp_)OP
				, TY_RES
				, rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END]
				, rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + 1]
				, CTX(rdwr_data))) {
		err_puts("[carve2::matmul] the product could not be emitted");
		return ACLEXPR_CARVE_NO;
	}

	*rdwr_prv_idval = ID;
	*rdwr_prv_extra = rdwr_lst_extra[0];
	rdwr_prv_extra->m_type_original = TY_RES;
	rdwr_prv_extra->m_mask_literal = 0;

	return ACLEXPR_CARVE_OK;
}
