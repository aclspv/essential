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

/** boolean operator where two operands must be evaluated. */

#include "./bool0.h"
#include <aclconst/specop.h>

#include <util/log.h>
#include <ae2f/pat/dbg.h>

#include <aclcur/common.h>
#include <aclexpr/carve/lvalue.h>
#include <aclexpr/curreg.h>
#include <aclmem.h>
#include <aclval.h>
#include <aclty/simd.h>

ae2f_inline_f static ae2f_ccconst aclspv_wrd_t	s_opcvrt(const aclspv_wrd_t c_op) {
	switch(c_op) {
		case ACLEXPR_OP2_AND_A:
		case ACLEXPR_OP2_AND:
			return SpvOpBitwiseAnd;

		case ACLEXPR_OP2_AND_L:
			return SpvOpLogicalAnd;

		case ACLEXPR_OP2_OR_A:
		case ACLEXPR_OP2_OR:
			return SpvOpBitwiseOr;

		case ACLEXPR_OP2_OR_L:
			return SpvOpLogicalOr;

		case ACLEXPR_OP2_XOR_A:
		case ACLEXPR_OP2_XOR:
			return SpvOpBitwiseXor;

		default:
			return 0;
	}
}

ae2f_inline_f static ae2f_ccconst aclspv_bool_t s_is_assign(const aclspv_wrd_t c) {
	switch(c) {
		case ACLEXPR_OP2_AND_A:
		case ACLEXPR_OP2_OR_A:
		case ACLEXPR_OP2_XOR_A:
			return 1;

		case ACLEXPR_OP2_AND_L:
		case ACLEXPR_OP2_OR_L:
		case ACLEXPR_OP2_AND:
		case ACLEXPR_OP2_OR:
		case ACLEXPR_OP2_XOR:
			return 0;

		default:
			ae2fpat_assertassume(0);
	}
}

/** `&&` and `||` are the LOGICAL operators: they take bool operands and
 * yield a bool. `& | ^` (and their compound-assign forms) are BITWISE:
 * the operands keep the integer type `s_decide_cast` decides. */
ae2f_inline_f static ae2f_ccconst aclspv_bool_t s_is_logical(const aclspv_wrd_t c) {
	switch(c) {
		case ACLEXPR_OP2_AND_L:
		case ACLEXPR_OP2_OR_L:
			return 1;

		case ACLEXPR_OP2_AND_A:
		case ACLEXPR_OP2_OR_A:
		case ACLEXPR_OP2_XOR_A:
		case ACLEXPR_OP2_AND:
		case ACLEXPR_OP2_OR:
		case ACLEXPR_OP2_XOR:
		default:
			return 0;
	}
}

#include <aclty/sclr.h>

static aclspv_id_t s_decide_cast(aclspv_id_t c_id0, aclspv_id_t c_id1, const h_aclspv_ctx_t h_ctx) {
	aclspv_id_t cls0, cls1;

	if(c_id0 == c_id1)
		return (aclspv_id_t) c_id0;

	/** one is 0? */
	unless(c_id0 && c_id1)
		return c_id0 ? c_id0 : c_id1;

	if(c_id1 > c_id0) {
		c_id0 ^= c_id1;
		c_id1 ^= c_id0;
		c_id0 ^= c_id1;
	}

	cls0 = aclty_get_simd_sclr(c_id0, h_ctx);
	cls1 = aclty_get_simd_sclr(c_id1, h_ctx);

	ae2f_ifezerr(cls0 && cls1) {
		return 0;
	}

	if(aclty_simd_chxg_sclr(c_id0, cls1, h_ctx) != c_id1) {
		ae2f_ifneznrm(aclty_is_sclr(c_id0))
			return c_id1;
		else	return 0;
	}

	ae2f_ifezerr(
			(cls0 == ACLSPV_ID_BOOL || aclty_is_sclr_int(cls0)) 
			&& (cls1 == ACLSPV_ID_BOOL || aclty_is_sclr_int(cls1))
		    ) {
		return 0;
	}

	/** same width, one unsigned: C's usual arithmetic conversions pick the
	 * UNSIGNED type (`u32 & i32` is unsigned). the enum order puts the
	 * unsigned spelling below the signed one, so the plain `cls0 < cls1 ?`
	 * would pick signed. */
	if(aclty_get_sclr_width(cls0) == aclty_get_sclr_width(cls1)) {
		if(aclty_is_sclr_uint(cls0) != aclty_is_sclr_uint(cls1))
			return aclty_is_sclr_uint(cls0) ? c_id0 : c_id1;
	}

	return cls0 < cls1 ? c_id1 : c_id0;
}

static aclspv_bool_t s_iter(
		aclspv_wrd_t					c_idx_oprnd,
		aclspv_id_t					c_type_oprnd,
		struct aclexpr_visit_data* const ae2f_restrict	rdwr_data,
		aclexpr_opbincfg_extra* const ae2f_restrict	rdwr_prv_extra,
		ae2f_unused h_scale_t				h_lst_scale,
		aclspv_wrd_t* const ae2f_restrict		rdwr_lst_scale_buf,
		aclexpr_opbincfg_extra* ae2f_restrict		rdwr_lst_extra
		)
{										
	if(rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID] != rdwr_lst_extra[c_idx_oprnd].m_type_original) {
		const acltrl_t OLD_LITERAL = rdwr_lst_extra[c_idx_oprnd].m_literal;			
		aclspv_id_t OLD_ID 									
			= rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + c_idx_oprnd];					
		rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + c_idx_oprnd] = (rdwr_data)->m_ctx->m_id_rsvd++;		

		switch(aclexpr_arithmetic_cast(
					OLD_ID
					, rdwr_lst_extra[c_idx_oprnd].m_type_original
					, rdwr_lst_extra[c_idx_oprnd].m_mask_literal
					, OLD_LITERAL
					, &rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + c_idx_oprnd]
					, c_type_oprnd
					, &rdwr_lst_extra[c_idx_oprnd].m_literal
					, (rdwr_data)->m_ctx
					))
		{
			default:
			case ACLEXPR_RET_FAILURE:
			case ACLEXPR_RET_NOT_THE_CASE:
				err_puts("[carve2::arithmetic_cast] OPITER"); return ACLEXPR_CARVE_NO;

			case ACLEXPR_RET_SUCCESS:
				rdwr_prv_extra->m_mask_literal &= 0;
				ae2f_fallthrough;

			case ACLEXPR_RET_SUCCESS_CONSTANT:
				rdwr_prv_extra->m_mask_literal &= 1;
				ae2f_fallthrough;

			case ACLEXPR_RET_SUCCESS_LITERAL:
				break;
		}
	}

	return ACLEXPR_CARVE_OK;
}

ae2f_inline_f static aclspv_id_t	s_ty_oprnd(
		aclspv_id_t	c_ty_origin,
		aclspv_bool_t	c_is_logical,
		h_aclspv_ctx_t	h_ctx
		) {
	unless(c_is_logical)
		return c_ty_origin;

	return aclty_simd_chxg_sclr(c_ty_origin, ACLSPV_ID_BOOL, h_ctx);
}

ae2f_inline_f static aclspv_id_t	s_ty_out(
		aclspv_id_t	c_ty_origin,
		aclspv_bool_t	c_is_logical,
		h_aclspv_ctx_t	h_ctx
		) { 
	return s_ty_oprnd(c_ty_origin, c_is_logical, h_ctx);
}

ae2f_inline_f static ae2f_ccconst struct acltrl_eval	s_eval2_ltrl(
		const acltrl_t	c_oprndA,
		const acltrl_t	c_oprndB,
		const enum SpvOp_	c_opcode,
		const enum ACLSPV_ID_	c_type
		)
{
	struct acltrl_eval RET;

	switch((uintmax_t)c_type) {
#define	EXPR_TWO(L_oper, L_mem, c_case)					\
		case	c_case:						\
									\
		RET.m_ret.L_mem = c_oprndA.L_mem L_oper c_oprndB.L_mem;	\
		RET.m_found = 1					\

		case ACLSPV_ID_I8:
		case ACLSPV_ID_I16:
		case ACLSPV_ID_I32:
		case ACLSPV_ID_I64:
			switch((uintmax_t)c_opcode) {
				EXPR_TWO(&&, m_api_intmax, SpvOpLogicalAnd); return RET;
				EXPR_TWO(||, m_api_intmax, SpvOpLogicalOr); return RET;
				EXPR_TWO(&, m_api_intmax, SpvOpBitwiseAnd); return RET;
				EXPR_TWO(|, m_api_intmax, SpvOpBitwiseOr); return RET;
				EXPR_TWO(^, m_api_intmax, SpvOpBitwiseXor); return RET;
				default:
				RET.m_ret.m_u64 = 0;
				RET.m_found = 0;
				return RET;
			}

		case ACLSPV_ID_U8:
		case ACLSPV_ID_U16:
		case ACLSPV_ID_U32:
		case ACLSPV_ID_U64:
			switch((uintmax_t)c_opcode) {
				EXPR_TWO(&&, m_api_uintmax, SpvOpLogicalAnd); return RET;
				EXPR_TWO(||, m_api_uintmax, SpvOpLogicalOr); return RET;
				EXPR_TWO(&, m_api_uintmax, SpvOpBitwiseAnd); return RET;
				EXPR_TWO(|, m_api_uintmax, SpvOpBitwiseOr); return RET;
				EXPR_TWO(^, m_api_uintmax, SpvOpBitwiseXor); return RET;
				default:
				RET.m_ret.m_u64 = 0;
				RET.m_found = 0;
				return RET;
			}

		case ACLSPV_ID_BOOL:
			switch((uintmax_t)c_opcode) {
				EXPR_TWO(&&, m_api_uintmax, SpvOpLogicalAnd); return RET;
				EXPR_TWO(||, m_api_uintmax, SpvOpLogicalOr); return RET;
				EXPR_TWO(&, m_api_uintmax, SpvOpBitwiseAnd); return RET;
				EXPR_TWO(|, m_api_uintmax, SpvOpBitwiseOr); return RET;
				EXPR_TWO(^, m_api_uintmax, SpvOpBitwiseXor); return RET;
				default:
				RET.m_ret.m_u64 = 0;
				RET.m_found = 0;
				return RET;
			}

		default:
			RET.m_ret.m_u64 = 0;
			RET.m_found = 0;
			return RET;
	}
	ae2f_unreachable();

#undef	EXPR_TWO
}

aclspv_bool_t aclexpr_carve2_bool0(
		struct aclexpr_visit_data	ae2fcc_arg_sarr_restrict(rdwr_data, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_prv_idval, 1),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_prv_extra, 1),
		h_scale_t			h_lst_scale,
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + 2),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_lst_extra, 2),
		acltrl_t			ae2fcc_arg_sarr_restrict(r_ltrl, 1)
		) {
	aclspv_wrd_t OPNATIVE = s_opcvrt(rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_OPCODE]);
	const aclspv_bool_t ISASS = s_is_assign(rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_OPCODE]);
	const aclspv_bool_t IS_LOGICAL = s_is_logical(rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_OPCODE]);
	aclspv_id_t TY_OPRND;

	/** the type the bitwise/logical operand pair promotes to. a BITWISE op
	 * on bool operands is an INTEGER operation in C (integer promotion):
	 * `(bool) & (bool)` is `int`, and its SPIR-V instruction is
	 * `OpBitwiseAnd %int`, never `OpBitwiseAnd %bool` (which is invalid). */
	aclspv_id_t TY_DECIDED = s_decide_cast(
			rdwr_lst_extra[0].m_type_original
			, rdwr_lst_extra[1].m_type_original
			, (rdwr_data)->m_ctx);

	unless(IS_LOGICAL) {
		if(aclty_get_simd_sclr(TY_DECIDED, rdwr_data->m_ctx) == ACLSPV_ID_BOOL
				&& TY_DECIDED) {
			TY_DECIDED = aclty_simd_chxg_sclr(
					TY_DECIDED
					, ACLSPV_ID_I32
					, rdwr_data->m_ctx);
		}
	}

	TY_OPRND = s_ty_oprnd(
			TY_DECIDED
			, IS_LOGICAL
			, rdwr_data->m_ctx);

	if(ISASS)
		rdwr_prv_extra->m_state0 |= (aclspv_wrd_t)ACLEXPR_OPCFGX_STATE0_NOPURE;

	rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESID] = *rdwr_prv_idval = (rdwr_data)->m_ctx->m_id_rsvd++;

	rdwr_prv_extra->m_type_original = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID]
		= s_ty_out(
				TY_DECIDED
				, IS_LOGICAL
				, rdwr_data->m_ctx);

	rdwr_prv_extra->m_mask_literal = rdwr_lst_extra[0].m_mask_literal & rdwr_lst_extra[1].m_mask_literal;


	ae2f_ifezerr(rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID]) {
		err_puts("[carve2::bool] no result type");
		err_prefix(0);
		err_call((void), fprintf(stderr, "[carve2::bool] opcode: %u %u\n"
					, (unsigned)rdwr_lst_extra[0].m_type_original
					, (unsigned)rdwr_lst_extra[1].m_type_original));
		return ACLEXPR_CARVE_NO;
	}

	ae2f_ifnezerr_strict(s_iter(
				0, TY_OPRND
				, rdwr_data, rdwr_prv_extra
				, h_lst_scale, rdwr_lst_scale_buf
				, rdwr_lst_extra
				))
		return ACLEXPR_CARVE_NO;

	ae2f_ifnezerr_strict(s_iter(
				1, TY_OPRND
				, rdwr_data, rdwr_prv_extra
				, h_lst_scale, rdwr_lst_scale_buf
				, rdwr_lst_extra))
		return ACLEXPR_CARVE_NO;

	ae2f_ifnezerr_strict(rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END] >= rdwr_data->m_ctx->m_id_rsvd)
		return ACLEXPR_CARVE_NO;

	ae2f_ifnezerr_strict(rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + 1] >= rdwr_data->m_ctx->m_id_rsvd)
		return ACLEXPR_CARVE_NO;

	rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_OPCODE] = OPNATIVE;

	switch(rdwr_prv_extra->m_mask_literal) {
		case ACLTRL_MASK_LTRL: 
		case ACLTRL_LTRL:
			{
				struct acltrl_eval EVAL_LIT 
					= s_eval2_ltrl(
							rdwr_lst_extra[0].m_literal
							, rdwr_lst_extra[1].m_literal
							, (enum SpvOp_)OPNATIVE
							,(enum ACLSPV_ID_)rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID]
						      );

				ae2f_ifnezerr_strict(EVAL_LIT.m_found) {
					*r_ltrl = rdwr_prv_extra->m_literal = EVAL_LIT.m_ret;
					rdwr_prv_extra->m_type_original = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID];


					ae2f_ifezerr(*rdwr_prv_idval = aclval_cfg_by_enum(EVAL_LIT.m_ret.m_api_uintmax, rdwr_data->m_ctx
								,(enum ACLSPV_ID_)rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID])) {
						err_puts("[carve2::bool] aclutil_mk_constant_val_by_enum");
						return ACLEXPR_CARVE_NO;
					}

				} else {
					err_puts("[carve2::bool] EVAL_LIT");
					return ACLEXPR_CARVE_NO;
				}

				break;
			}

		case ACLTRL_MASK_RT:
			/** runtime: the operation is a graph node, flushed by aclcur_emit(). */
			ae2f_ifezerr(*rdwr_prv_idval = aclcur_cfg_op2(
						rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESID]
						, (enum SpvOp_)OPNATIVE
						, rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID]
						, rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END]
						, rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + 1]
						, rdwr_data->m_ctx))
				return ACLEXPR_CARVE_NO;
			break;

		case ACLTRL_MASK_CONST:
			ae2f_ifezerr(*rdwr_prv_idval = aclconst_specop(
						rdwr_lst_scale_buf
						, 6
						, rdwr_data->m_ctx)) return ACLEXPR_CARVE_NO;
			break;

		default:
			err_puts(("unknown literal"));
			ae2f_unreachable();
	}

	if(ISASS) {
		/** view-rooted (`a[i] &= x`), vector element (`v[i] &= x`) or plain
		 * variable: one shared store-back, keyed on what the l-value's own
		 * read recorded on extra[0]. */
		ae2f_ifezerr(aclexpr_lvalue_storeback(
					rdwr_lst_extra
					, *rdwr_prv_idval
					, rdwr_data->m_ctx
					, "[carve2::bool0] the l-value store back failed")) {
			return ACLEXPR_CARVE_NO;
		}
	}

	return ACLEXPR_CARVE_OK;
}
