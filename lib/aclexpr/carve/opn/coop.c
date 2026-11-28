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

#include "./coop.h"

#include <aclexpr/carve/util.h>
#include <aclattr/matmgr.h>

#include <aclty.h>
#include <aclcur/common.h>
#include <aclcur/opX.h>
#include <aclctx/err.h>

#include <util/log.h>

/** the matrix type a cooperative call works on, and the declaration whose
 * major order describes its storage. */
static aclspv_id_t s_coop_mat_ty(
		const aclspv_wrd_t			c_op,
		const aclspv_wrd_t			c_ty_result,
		const aclexpr_opbincfg_extra* ae2f_restrict rd_extra,
		ae2f_unused h_aclspv_ctx_t		h_ctx
		) {
	switch(c_op) {
		default:
		case ACLEXPR_OPN_COOPLOAD:
			/** the load ANSWERS the matrix. */
			return c_ty_result;

		case ACLEXPR_OPN_COOPSTORE:
			/** the store's matrix is its second operand. */
			return rd_extra[1].m_type_original;

		case ACLEXPR_OPN_COOPFMA:
		case ACLEXPR_OPN_COOPLEN:
			/** the matrix is the first operand. */
			return rd_extra[0].m_type_original;
	}
}

aclspv_bool_t aclexpr_carve_opn_coop(
		struct aclexpr_visit_data	ae2fcc_arg_sarr_restrict(rdwr_data, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_prv_idval, 1),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_prv_extra, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + 2),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_lst_extra, 2),
		ae2f_unused acltrl_t		ae2fcc_arg_sarr_restrict(r_ltrl, 1)
		) {
	const aclspv_wrd_t	OP	= rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_OPCODE];
	const aclspv_id_t	TY_RES	= rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID];
	const aclspv_id_t	TY_MAT	= s_coop_mat_ty(OP, TY_RES, rdwr_lst_extra, CTX(rdwr_data));
	const aclty_t* ae2f_restrict	P_MAT;
	aclspv_id_t		OPS[4];
	aclspv_wrd_t		NUM_OP = 0;
	aclspv_id_t		ID_LAYOUT;
	aclspv_id_t		ID_STRIDE;
	aclspv_wrd_t		LAYOUT;
	aclspv_wrd_t		STRIDE;

	ae2f_ifezerr(TY_MAT) {
		err_puts("[carve::coop] no matrix type");
		return ACLEXPR_CARVE_NO;
	}

	/** a LENGTH answers a count of a TYPE: it names no storage and takes no
	 * value, so the matrix type alone is the operand. */
	if(OP == ACLEXPR_OPN_COOPLEN) {
		aclspv_id_t ID_LEN;

		P_MAT = aclty_find(TY_MAT, CTX(rdwr_data));

		unless(P_MAT && P_MAT->m_class == ACLTY_MAT
				&& P_MAT->m_info.m_mat.m_coop) {
			err_puts("[carve::coop] the operand is not a cooperative matrix");
			_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
			return ACLEXPR_CARVE_NO;
		}

		/** the length is an UNSIGNED 32-bit integer: the instruction says so,
		 * and a signed declaration would emit a module a validator rejects. */
		unless(aclty_is_sclr_uint(TY_RES) && aclty_get_sclr_width(TY_RES) == 32) {
			err_puts("[carve::coop] the length's declared result is not a 32-bit unsigned integer");
			_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
			return ACLEXPR_CARVE_NO;
		}

		OPS[0] = TY_MAT;

		ae2f_ifezerr(ID_LEN = aclcur_cfg_opx(
					0
					, SpvOpCooperativeMatrixLengthKHR
					, TY_RES
					, OPS
					, 1
					, CTX(rdwr_data))) {
			err_puts("[carve::coop] the cooperative length failed");
			return ACLEXPR_CARVE_NO;
		}

		*rdwr_prv_idval = ID_LEN;
		*rdwr_prv_extra = rdwr_lst_extra[0];
		rdwr_prv_extra->m_type_original = TY_RES;
		rdwr_prv_extra->m_mask_literal = 0;

		return ACLEXPR_CARVE_OK;
	}

	P_MAT = aclty_find(TY_MAT, CTX(rdwr_data));

	unless(P_MAT && P_MAT->m_class == ACLTY_MAT && P_MAT->m_info.m_mat.m_coop) {
		err_puts("[carve::coop] the operand is not a cooperative matrix");
		_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
		return ACLEXPR_CARVE_NO;
	}

	/** the layout is the DECLARATION's, and it is a type operand's cousin:
	 * an id of an integer constant. */
	/** a load's order was read from the call's own type at visit time; a
	 * store reads the matrix argument's declaration here. */
	LAYOUT = (OP == ACLEXPR_OPN_COOPLOAD
			? (aclspv_bool_t)rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_SPECCONSTANTOP]
			: aclattr_matmgr_row(
				rdwr_lst_extra[1].m_cursor
				, clang_getCursorType(rdwr_lst_extra[1].m_cursor)))
		? 0 : 1;

	ae2f_ifezerr(ID_LAYOUT = aclutil_mk_constant_val_id(LAYOUT, CTX(rdwr_data)))
		return ACLEXPR_CARVE_NO;

	/** a spelled stride is the buffer's own; otherwise it is the type's step,
	 * exactly what a `MatrixStride` would be. the visitor evaluated the
	 * spelled one off its own argument, so it rides the scale as a number. */
	{
		const aclspv_wrd_t SPELLED
			= rdwr_lst_extra[rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_NUMOPRND]]
				.m_literal.m_wrd;

		if(SPELLED != 0xFFFFFFFF) {
			STRIDE = SPELLED;

			/** a stride smaller than one element cannot describe a step. */
			{
				const aclspv_wrd_t ELM_SZ
					= aclty_getsize(
							P_MAT->m_info.m_mat.m_type
							, CTX(rdwr_data)).m_lit.m_wrd;

				ae2f_ifnezerr_strict(!ELM_SZ || STRIDE < ELM_SZ) {
					err_puts("[carve::coop] the stride is smaller than one element");
					_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED);
					return ACLEXPR_CARVE_NO;
				}
			}
		} else {
			aclspv_id_t TY_STEP;

			ae2f_ifezerr(TY_STEP = aclty_mk_vec(
						P_MAT->m_info.m_mat.m_type
						, LAYOUT == 0
							? P_MAT->m_info.m_mat.m_num_cols
							: P_MAT->m_info.m_mat.m_num_rows
						, CTX(rdwr_data)))
				return ACLEXPR_CARVE_NO;

			STRIDE = aclty_getsize(TY_STEP, CTX(rdwr_data)).m_lit.m_wrd;
		}
	}

	ae2f_ifezerr(ID_STRIDE = aclutil_mk_constant_val_id(STRIDE, CTX(rdwr_data)))
		return ACLEXPR_CARVE_NO;

	/** the product-plus-accumulator takes its three matrices in order and
	 * nothing else: the optional Cooperative Matrix Operands mask only
	 * carries signedness and saturation bits, which a float component — the
	 * only component a matrix has here — never needs. */
	if(OP == ACLEXPR_OPN_COOPFMA) {
		/** the operands are A, B and the accumulator, in that order: spir-v
		 * identifies each by the USE of its type, so the order is not a
		 * convention this compiler may choose. */
		static const aclspv_wrd_t USE[3] = { 0, 1, 2 };
		static const char* const NAME[3] = { "A", "B", "accumulator" };
		aclspv_wrd_t I;

		for(I = 0; I < 3; ++I) {
			const aclspv_id_t TY_OP = rdwr_lst_extra[I].m_type_original;
			const aclty_t* ae2f_restrict P_OP = aclty_find(TY_OP, CTX(rdwr_data));

			unless(P_OP && P_OP->m_class == ACLTY_MAT && P_OP->m_info.m_mat.m_coop) {
				err_puts("[carve::coop] an fma operand is not a cooperative matrix");
				_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
				return ACLEXPR_CARVE_NO;
			}

			if(P_OP->m_info.m_mat.m_coop_use != USE[I]) {
				err_prefix();
				err_call((void), fprintf(stderr
							, "[carve::coop] the %s operand has use %u, want %u\n"
							, NAME[I]
							, (unsigned)P_OP->m_info.m_mat.m_coop_use
							, (unsigned)USE[I]));
				_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
				return ACLEXPR_CARVE_NO;
			}

			OPS[NUM_OP++] = rdwr_lst_scale_buf[
				ACLEXPR_OPBINCFG_END + I];
		}

		if(rdwr_lst_extra[3].m_literal.m_wrd
				&& rdwr_lst_extra[3].m_literal.m_wrd != 0xFFFFFFFF) {
			err_puts("[carve::coop] only the None operand mask is supported");
			_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED);
			return ACLEXPR_CARVE_NO;
		}

		{
			aclspv_id_t ID_FMA;

			ae2f_ifezerr(ID_FMA = aclcur_cfg_opx(
						0
						, SpvOpCooperativeMatrixMulAddKHR
						, TY_RES
						, OPS
						, NUM_OP
						, CTX(rdwr_data))) {
				err_puts("[carve::coop] the cooperative fma failed");
				return ACLEXPR_CARVE_NO;
			}

			*rdwr_prv_idval = ID_FMA;
			*rdwr_prv_extra = rdwr_lst_extra[0];
			rdwr_prv_extra->m_type_original = TY_RES;
			rdwr_prv_extra->m_mask_literal = 0;

			return ACLEXPR_CARVE_OK;
		}
	}

	OPS[NUM_OP++] = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END];

	if(OP == ACLEXPR_OPN_COOPSTORE)
		OPS[NUM_OP++] = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + 1];

	OPS[NUM_OP++] = ID_LAYOUT;
	OPS[NUM_OP++] = ID_STRIDE;

	if(OP == ACLEXPR_OPN_COOPLOAD) {
		*rdwr_prv_idval = aclcur_cfg_opx(
					0
				, SpvOpCooperativeMatrixLoadKHR
				, TY_RES
				, OPS
				, NUM_OP
				, CTX(rdwr_data));
		ae2f_ifezerr(*rdwr_prv_idval) {
			err_puts("[carve::coop] the cooperative load failed");
			return ACLEXPR_CARVE_NO;
		}

		*rdwr_prv_extra = rdwr_lst_extra[0];
		rdwr_prv_extra->m_type_original = TY_RES;
		rdwr_prv_extra->m_mask_literal = 0;

		return ACLEXPR_CARVE_OK;
	}

	/** a store answers nothing: its node has no result type, so nothing can
	 * refer to it — EFFECT is what keeps it in the module. the expression's
	 * own value is nothing, and its type is void so no consumer converts it. */
	{
		const aclspv_id_t ID_ST = aclcur_cfg_opx(
				0
				, SpvOpCooperativeMatrixStoreKHR
				, 0
				, OPS
				, NUM_OP
				, CTX(rdwr_data));
		h_aclcur_t P;

		ae2f_ifezerr(ID_ST) {
			err_puts("[carve::coop] the cooperative store failed");
			_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
			return ACLEXPR_CARVE_NO;
		}

		P = aclcur_get_node(ID_ST, CTX(rdwr_data));

		ae2f_ifnezerr(P)
			P->m_flag0 |= aclcur_flag0(ACLCUR_FLAG0_EFFECT);
	}

	*rdwr_prv_idval = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + 1];
	*rdwr_prv_extra = rdwr_lst_extra[1];
	rdwr_prv_extra->m_type_original = ACLSPV_ID_VOID;
	rdwr_prv_extra->m_mask_literal = ACLTRL_MASK_RT;
	rdwr_prv_extra->m_state0 |= (aclspv_wrd_t)ACLEXPR_OPCFGX_STATE0_NOPURE;

	return ACLEXPR_CARVE_OK;
}
