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

#include "./arithmetic.h"
#include <aclctx/err.h>

#include <aclexpr/carve/util.h>
#include <aclexpr/carve/ptr.h>
#include <aclexpr/carve/lvalue.h>
#include <aclcur/common.h>
#include <aclcur/op.h>
#include <aclexpr/curreg.h>
#include <aclconst/specop.h>
#include <aclmem.h>

#include <aclutil/wrdemit.h>
#include <aclctx/capability.h>
#include <aclctx/extension.h>
#include <ae2f/cc/switchctl.h>
#include <ae2f/pat/dbg.h>

enum S_ARITHMETIC_ {
	S_ARITHMETIC_ADD	= ACLEXPR_OP2_ADD,
	S_ARITHMETIC_ADDX	= ACLEXPR_OP2_ADDASS,
	S_ARITHMETIC_SUB	= ACLEXPR_OP2_SUB,
	S_ARITHMETIC_SUBX	= ACLEXPR_OP2_SUBASS,
	S_ARITHMETIC_MUL	= ACLEXPR_OP2_MUL,
	S_ARITHMETIC_MULX	= ACLEXPR_OP2_MULASS,
	S_ARITHMETIC_DIV	= ACLEXPR_OP2_DIV,
	S_ARITHMETIC_DIVX	= ACLEXPR_OP2_DIVASS,
	S_ARITHMETIC_REM	= ACLEXPR_OP2_REM,
	S_ARITHMETIC_REMX	= ACLEXPR_OP2_REMASS
};

ae2f_inline_f static ae2f_ccconst aclspv_bool_t s_is_assign(aclspv_wrd_t c_opcode) {

	switch(c_opcode) {
		case S_ARITHMETIC_ADD:
		case S_ARITHMETIC_DIV:
		case S_ARITHMETIC_MUL:
		case S_ARITHMETIC_REM:
		case S_ARITHMETIC_SUB:
		default:
			return 0;

		case S_ARITHMETIC_ADDX:
		case S_ARITHMETIC_DIVX:
		case S_ARITHMETIC_MULX:
		case S_ARITHMETIC_SUBX:
		case S_ARITHMETIC_REMX:
			return 1;
	}
}

ae2f_inline_f static ae2f_ccpure aclspv_opcode_t s_op_to_spv(
		const aclspv_id_t c_id,
		const aclspv_wrd_t c_op2,
		const h_aclspv_ctx_t	h_ctx
		)
{
	aclspv_id_t	ID = aclty_get_simd_sclr(c_id, h_ctx);

	/** SPV_EXT_ocp_microscaling_types defines no arithmetic for the FP4
	 * encoding, SPV_EXT_float8 defines none at all, and SPV_KHR_bfloat16
	 * defines none unless __ACLSPV_BF16_ARITHMETIC enables
	 * SPV_EXT_bfloat16_arithmetic. the caller turns a 0 return into a hard
	 * compile error. */
#if	__ACLSPV_SCLR_BF16 && !__ACLSPV_BF16_ARITHMETIC
	if(ID == ACLSPV_ID_BF16)
		return 0;
#endif
#if	__ACLSPV_SCLR_F4_E2M1
	if(ID == ACLSPV_ID_F4_E2M1)
		return 0;
#endif
#if	__ACLSPV_SCLR_F6_E2M3
	if(ID == ACLSPV_ID_F6_E2M3)
		return 0;
#endif
#if	__ACLSPV_SCLR_F6_E3M2
	if(ID == ACLSPV_ID_F6_E3M2)
		return 0;
#endif
#if	__ACLSPV_SCLR_F8_E4M3
	if(ID == ACLSPV_ID_F8_E4M3)
		return 0;
#endif
#if	__ACLSPV_SCLR_F8_E5M2
	if(ID == ACLSPV_ID_F8_E5M2)
		return 0;
#endif
#if	__ACLSPV_SCLR_F8_E8M0
	if(ID == ACLSPV_ID_F8_E8M0)
		return 0;
#endif

	switch((enum S_ARITHMETIC_)c_op2) {
		default:
			return 0;

		case S_ARITHMETIC_ADD:
		case S_ARITHMETIC_ADDX:
			if(aclty_is_sclr_int(ID))
				return SpvOpIAdd;
			else if(aclty_is_sclr_flt(ID))
				return SpvOpFAdd;
			else return 0;

		case S_ARITHMETIC_DIV:
		case S_ARITHMETIC_DIVX:
			if(aclty_is_sclr_sint(ID))
				return SpvOpSDiv;
			else if (aclty_is_sclr_uint(ID))
				return SpvOpUDiv;
			else if(aclty_is_sclr_flt(ID))
				return SpvOpFDiv;
			else return 0;

		case S_ARITHMETIC_MUL:
		case S_ARITHMETIC_MULX:
			if(aclty_is_sclr_sint(ID))
				return SpvOpIMul;
			else if (aclty_is_sclr_uint(ID))
				return SpvOpIMul;
			else if(aclty_is_sclr_flt(ID))
				return SpvOpFMul;
			else return 0;

		case S_ARITHMETIC_REM:
		case S_ARITHMETIC_REMX:
			if(aclty_is_sclr_sint(ID))
				return SpvOpSRem;
			else if (aclty_is_sclr_uint(ID))
				return SpvOpUMod;
			else if(aclty_is_sclr_flt(ID))
				return SpvOpFMod;
			else return 0;

		case S_ARITHMETIC_SUB:
		case S_ARITHMETIC_SUBX:
			if(aclty_is_sclr_sint(ID))
				return SpvOpISub;
			else if (aclty_is_sclr_uint(ID))
				return SpvOpISub;
			else if(aclty_is_sclr_flt(ID))
				return SpvOpFSub;
			else return 0;
	}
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
				EXPR_TWO(+, m_api_intmax, SpvOpIAdd); return RET;
				EXPR_TWO(-, m_api_intmax, SpvOpISub); return RET;
				EXPR_TWO(*, m_api_intmax, SpvOpIMul); return RET;
				EXPR_TWO(/, m_api_intmax, SpvOpSDiv); return RET;
				EXPR_TWO(%, m_api_intmax, SpvOpSRem); return RET;

				case SpvOpSLessThan:
				RET.m_ret.m_api_intmax = c_oprndA.m_api_intmax < c_oprndB.m_api_intmax;
				RET.m_found = 1; return RET;
				case SpvOpSLessThanEqual:
				RET.m_ret.m_api_intmax = c_oprndA.m_api_intmax <= c_oprndB.m_api_intmax;
				RET.m_found = 1; return RET;
				case SpvOpSGreaterThan:
				RET.m_ret.m_api_intmax = c_oprndA.m_api_intmax > c_oprndB.m_api_intmax;
				RET.m_found = 1; return RET;
				case SpvOpSGreaterThanEqual:
				RET.m_ret.m_api_intmax = c_oprndA.m_api_intmax >= c_oprndB.m_api_intmax;
				RET.m_found = 1; return RET;
				case SpvOpIEqual:
				RET.m_ret.m_api_intmax = c_oprndA.m_api_intmax == c_oprndB.m_api_intmax;
				RET.m_found = 1; return RET;
				case SpvOpINotEqual:
				RET.m_ret.m_api_intmax = c_oprndA.m_api_intmax != c_oprndB.m_api_intmax;
				RET.m_found = 1; return RET;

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
				EXPR_TWO(+, m_api_uintmax, SpvOpIAdd); return RET;
				EXPR_TWO(-, m_api_uintmax, SpvOpISub); return RET;
				EXPR_TWO(*, m_api_uintmax, SpvOpIMul); return RET;
				EXPR_TWO(/, m_api_uintmax, SpvOpUDiv); return RET;
				EXPR_TWO(%, m_api_uintmax, SpvOpSRem); return RET;

				case SpvOpSLessThan:
				RET.m_ret.m_api_uintmax = c_oprndA.m_api_uintmax < c_oprndB.m_api_uintmax;
				RET.m_found = 1; return RET;
				case SpvOpSLessThanEqual:
				RET.m_ret.m_api_uintmax = c_oprndA.m_api_uintmax <= c_oprndB.m_api_uintmax;
				RET.m_found = 1; return RET;
				case SpvOpSGreaterThan:
				RET.m_ret.m_api_uintmax = c_oprndA.m_api_uintmax > c_oprndB.m_api_uintmax;
				RET.m_found = 1; return RET;
				case SpvOpSGreaterThanEqual:
				RET.m_ret.m_api_uintmax = c_oprndA.m_api_uintmax >= c_oprndB.m_api_uintmax;
				RET.m_found = 1; return RET;
				case SpvOpIEqual:
				RET.m_ret.m_api_uintmax = c_oprndA.m_api_uintmax == c_oprndB.m_api_uintmax;
				RET.m_found = 1; return RET;
				case SpvOpINotEqual:
				RET.m_ret.m_api_uintmax = c_oprndA.m_api_uintmax != c_oprndB.m_api_uintmax;
				RET.m_found = 1; return RET;

				default:
				RET.m_ret.m_u64 = 0;
				RET.m_found = 0;
				return RET;
			}

		case ACLSPV_ID_F32:
			switch((uintmax_t)c_opcode) {
				EXPR_TWO(+, m_flt, SpvOpFAdd); return RET;
				EXPR_TWO(-, m_flt, SpvOpFSub); return RET;
				EXPR_TWO(/, m_flt, SpvOpFDiv); return RET;
				EXPR_TWO(*, m_flt, SpvOpFMul); return RET;

				default:
				RET.m_ret.m_u64 = 0;
				RET.m_found = 0;
				return RET;
			}

		case ACLSPV_ID_F64:
			switch((uintmax_t)c_opcode) {
				EXPR_TWO(+, m_dbl, SpvOpFAdd); return RET;
				EXPR_TWO(-, m_dbl, SpvOpFSub); return RET;
				EXPR_TWO(/, m_dbl, SpvOpFDiv); return RET;
				EXPR_TWO(*, m_dbl, SpvOpFMul); return RET;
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

static aclspv_wrd_t s_decide_cast(aclspv_id_t c_id0, aclspv_id_t c_id1, const h_aclspv_ctx_t h_ctx) {
	aclspv_id_t cls0, cls1; 

	if(c_id0 == c_id1)
		return c_id0;

	/** sorting to make it simpler */
	if(c_id1 < c_id0) {
		aclspv_id_t tmp;
		tmp = c_id0;
		c_id0 = c_id1;
		c_id1 = tmp;
	}

	cls0 = aclty_get_simd_sclr(c_id0, h_ctx);
	cls1 = aclty_get_simd_sclr(c_id1, h_ctx);

	/** one is 0? */
	unless(c_id0)
		return c_id1;

	ae2f_ifezerr(cls0 && cls1)
		return 0;

	if(aclty_simd_chxg_sclr(c_id0, cls1, h_ctx) != c_id1) {
		/** shape is not same. if */	
		ae2f_ifneznrm_strict(c_id0 == cls0) return c_id1;
		return 0;
	}

	/** shape is same */
	return cls0 < cls1 ? c_id1 : c_id0;
}

#include <ae2f/cc/arg_sarr.h>
#include <aclval/nil.h>
static aclspv_bool_t s_negate(
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(r_extra, 1),
		aclspv_id_t			ae2fcc_arg_sarr_restrict(r_id, 1),
		const aclexpr_opbincfg_extra	ae2fcc_arg_sarr_restrict(rd_extra, 2),
		aclspv_wrd_t ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + 2),
		h_aclspv_ctx_t			h_ctx
		)
{
	const aclspv_wrd_t opcode_old = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_OPCODE];

	unless(aclval_cfg_nil(
				rd_extra[0].m_type_original
				, h_ctx) == rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END]) {
		*r_id = 0;
		return 0;
	}

	switch(opcode_old) {
		case SpvOpFSub:
			rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_OPCODE] = SpvOpFNegate;
			break;

		case SpvOpISub:
			rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_OPCODE] = SpvOpSNegate;
			break;

		default:
			/** not a negation. the id the caller pre-allocated is not a
			 * value: release it, so the result switch below creates the
			 * real node or constant. */
			*r_id = 0;
			return 0;
	}

	switch(r_extra->m_mask_literal) {
		default:
		case ACLTRL_MASK_LTRL:
		case ACLTRL_LTRL:
			*r_id = 0;
			rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_OPCODE] = opcode_old;

			return 0;

		case ACLTRL_CONST:
			rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END] = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + 1];
			return !(*r_id = aclconst_specop(rdwr_lst_scale_buf, 5, h_ctx));

		case ACLTRL_RT:
			return !(*r_id = aclcur_cfg_op1(0
						, (enum SpvOp_)rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_OPCODE]
						, rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID]
						, rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + 1]
						, h_ctx
						));
	}

	ae2f_unreachable();
}

/** 0 when succeed */
aclspv_bool_t aclexpr_carve2_arithmetic_do(
		acltrl_t			ae2fcc_arg_sarr_restrict(r_ltrl, 1),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(r_extra, 1),
		aclspv_id_t			ae2fcc_arg_sarr_restrict(r_id, 1),
		const aclexpr_opbincfg_extra	ae2fcc_arg_sarr_restrict(rd_extra, 2),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + 2),
		h_aclspv_ctx_t			h_ctx
		) {
	const aclspv_bool_t IS_ASSIGN = s_is_assign(rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_OPCODE]);

	if(IS_ASSIGN)
		r_extra->m_state0 |= (aclspv_wrd_t)ACLEXPR_OPCFGX_STATE0_NOPURE;

	if(
			aclty_is_sclr_flt(aclty_get_simd_sclr(rd_extra[0].m_type_original, h_ctx))
			|| aclty_is_sclr_flt(aclty_get_simd_sclr(rd_extra[1].m_type_original, h_ctx))
	  ) {
#if	__ACLSPV_OpCapabilityKernel
		if(aclctx_add_capability_by_flag(h_ctx, SpvCapabilityKernel))
#endif
		{
			fixme_puts("this is float. make sure we can do it constantly with Kernel capability.");
			/** preserve LITERAL path for constant folding (aclval_cfg_by_enum)
			 * so that OpConstant is emitted in dominating section instead of
			 * OpFSub inside one if-arm only. Fixes dominance error in
			 * chained if-else (t16_vs_main / gl-simple test). */
			if ((r_extra->m_mask_literal & ACLTRL_LTRL) == 0)
				r_extra->m_mask_literal = ACLTRL_MASK_RT;
			else
				r_extra->m_mask_literal &= ~(aclspv_wrd_t)(ACLTRL_CONST);
		}
	}

#if	__ACLSPV_SCLR_BF16 && __ACLSPV_BF16_ARITHMETIC
	/** bf16 arithmetic is native through SPV_EXT_bfloat16_arithmetic. */
	if(aclty_get_simd_sclr(
				rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID], h_ctx)
			== ACLSPV_ID_BF16) {
		ae2f_ifezerr(aclctx_add_extension_by_flag(
					h_ctx, "SPV_EXT_bfloat16_arithmetic"))
			return 1;
		ae2f_ifezerr(aclctx_add_capability_by_flag(
					h_ctx, SpvCapabilityBFloat16ArithmeticEXT))
			return 1;
	}
#endif

	ae2f_ifezerr(rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_OPCODE] = s_op_to_spv(
				ACLEXPR_OPBINCFG_RESTYID[rdwr_lst_scale_buf]
				, (ACLEXPR_OPBINCFG_OPCODE[rdwr_lst_scale_buf])
				, h_ctx
				)) {
		/** no SPIR-V arithmetic for this scalar (bf16 without the EXT, fp8):
		 * a hard error, not a silently dropped operation. */
		err_puts(("[carve2::arithmetic] no SPIR-V arithmetic for this type"));
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	} else {
		dbg_prefix(a);
		dbg_call((void), (fprintf(stderr, "SpvOp_[%u]\n", rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_OPCODE])));
	}

	ae2f_ifnezerr_strict(rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END] >= h_ctx->m_id)
		return 1;

	ae2f_ifnezerr_strict(rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + 1] >= h_ctx->m_id)
		return 1;

#if	1
	ae2f_ifnezerr(s_negate(r_extra, r_id, rd_extra, rdwr_lst_scale_buf, h_ctx))
		return 1;
#endif

	unless(*r_id) switch(r_extra->m_mask_literal) {
		case ACLTRL_MASK_LTRL:
		case ACLTRL_LTRL:
			{
				struct acltrl_eval EVAL_LIT
					= s_eval2_ltrl(
							rd_extra[0].m_literal
							, rd_extra[1].m_literal
							, (enum SpvOp_)rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_OPCODE]
							,(enum ACLSPV_ID_)rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID]
						      );

				ae2f_ifnezerr_strict(EVAL_LIT.m_found) {
					dbg_puts(("The result is literal."));
					*r_ltrl =  r_extra->m_literal = EVAL_LIT.m_ret;
					r_extra->m_type_original = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID];

					ae2f_ifezerr(*r_id = aclval_cfg_by_enum(EVAL_LIT.m_ret.m_api_uintmax, h_ctx
								, (enum ACLSPV_ID_)rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID])) {
						err_puts("[carve2::arithmetic] aclutil_mk_constant_val_by_enum");
						return 1;
					}

					dbg_prefix();
					dbg_call((void), fprintf(stderr, "literal id: %u\n", *r_id));
					break;
				} else {
					err_puts("[carve2::arithmetic] EVAL_LIT");
					return 1;
				}
			}

			break;


		case ACLTRL_MASK_CONST:
			ae2f_ifezerr(*r_id = aclconst_specop(
						rdwr_lst_scale_buf
						, 6
						, h_ctx)) return 1;
			break;

		case ACLTRL_MASK_RT:

			/** runtime: the operation is a graph node, flushed by aclcur_emit(). */
			{
				aclspv_id_t TY_RES = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID];

				ae2f_ifezerr(*r_id = aclcur_cfg_op2(
							rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESID]
							, (enum SpvOp_)rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_OPCODE]
							, TY_RES
							, rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END]
							, rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + 1]
							, h_ctx))
					return 1;
			}

			break;

		default:
			err_puts(("unknown literal"));
			ae2f_unreachable();
	}

	if(IS_ASSIGN) {
		/** view-rooted (`*q += x`, `p->m += x`, `a[i] += x`), vector element
		 * (`v[i] += x`) or plain variable: one shared store-back, keyed on
		 * what the l-value's own read recorded on operand 0's extra. the
		 * result extra is not that extra — it never saw the l-value. */
		ae2f_ifezerr(aclexpr_lvalue_storeback(
					&rd_extra[0]
					, *r_id
					, h_ctx
					, "[carve2::arithmetic] the l-value store back failed")) {
			return 1;
		}
	}

	return 0;
}

/** POINTER ARITHMETIC under a physical model.
 *
 * `p + n` | `n + p` | `p - n` are `OpPtrAccessChain`: the element operand is
 * scaled by the `ArrayStride` the pointer type carries, which is the pointee's
 * size — the same number `p[i]` uses. `p - q` is `OpPtrDiff`, the element
 * distance between two addresses.
 *
 * @return 1 when this lane carved (the result is filled in), 0 when neither
 * operand is a pointer, -1 when it is pointer arithmetic that has no
 * instruction — reported, and the caller must fail.
 * */
static int s_ptr_arith(
		aclspv_wrd_t* ae2f_restrict		rdwr_scale_buf,
		aclexpr_opbincfg_extra* ae2f_restrict	rdwr_extra,
		aclspv_id_t* ae2f_restrict		r_id,
		const aclspv_bool_t			c_is_assign,
		h_aclspv_ctx_t				h_ctx
		 ) {
	const aclexpr_opbincfg_extra* const rd_in_extra = rdwr_extra;
	const aclspv_wrd_t	OP	= rdwr_scale_buf[ACLEXPR_OPBINCFG_OPCODE];
	const aclspv_id_t	T0	= rd_in_extra[0].m_type_original;
	const aclspv_id_t	T1	= rd_in_extra[1].m_type_original;
	const aclty_t* ae2f_restrict p0	= T0 ? aclty_find(T0, h_ctx) : 0;
	const aclty_t* ae2f_restrict p1	= T1 ? aclty_find(T1, h_ctx) : 0;
	const aclspv_bool_t A_PTR = (aclspv_bool_t)(p0 && p0->m_class == ACLTY_PTR);
	const aclspv_bool_t B_PTR = (aclspv_bool_t)(p1 && p1->m_class == ACLTY_PTR);
	const aclspv_bool_t IS_ADD = (aclspv_bool_t)(OP == (aclspv_wrd_t)S_ARITHMETIC_ADD
			|| OP == (aclspv_wrd_t)S_ARITHMETIC_ADDX);
	const aclspv_bool_t IS_SUB = (aclspv_bool_t)(OP == (aclspv_wrd_t)S_ARITHMETIC_SUB
			|| OP == (aclspv_wrd_t)S_ARITHMETIC_SUBX);
	aclspv_id_t		TY_RES;
	aclspv_id_t		ID;

	unless(A_PTR || B_PTR)
		return 0;

	/* a pointer times, divides or compares here: not arithmetic on a step. */
	unless(IS_ADD || IS_SUB) {
		const char MSG[] =
			"[carve2::arithmetic] a pointer takes `+` and `-` only, and "
			"only with an integer or another pointer";

		if(h_ctx->m_diag)
			(void)acldiag_push_msg(
					h_ctx->m_diag
					, ACLSPV_DIAG_CLASS_REJECT
					, ACLSPV_DIAG_SEVERITY_ERR
					, ACLSPV_DIAG_CODE_POINTER_ARITHMETIC
					, (aclspv_diagelm_idx_t)0xFFFFFFFFu
					, MSG
					, (aclspv_wrd_t)(sizeof(MSG) - 1u));
		_aclctx_err(h_ctx, ACLSPV_COMPILE_REJECT);
		return -1;
	}

	/** `p - q`: the element distance between two addresses. */
	if(A_PTR && B_PTR) {
		unless(IS_SUB) {
			const char MSG[] =
				"[carve2::arithmetic] two pointers can only be "
				"SUBTRACTED, and the result is an integer";

			if(h_ctx->m_diag)
				(void)acldiag_push_msg(
						h_ctx->m_diag
						, ACLSPV_DIAG_CLASS_REJECT
						, ACLSPV_DIAG_SEVERITY_ERR
						, ACLSPV_DIAG_CODE_POINTER_ARITHMETIC
						, (aclspv_diagelm_idx_t)0xFFFFFFFFu
						, MSG
						, (aclspv_wrd_t)(sizeof(MSG) - 1u));
			_aclctx_err(h_ctx, ACLSPV_COMPILE_REJECT);
			return -1;
		}

		ae2f_ifezerr(TY_RES = aclty_mk_default(ACLSPV_ID_I32, h_ctx))
			return -1;

		ae2f_ifezerr(ID = aclcur_cfg_op2(
					0
					, SpvOpPtrDiff
					, TY_RES
					, rdwr_scale_buf[ACLEXPR_OPBINCFG_END]
					, rdwr_scale_buf[ACLEXPR_OPBINCFG_END + 1]
					, h_ctx))
			return -1;
	}
	else {
		const aclspv_wrd_t P	= A_PTR ? 0 : 1;
		const aclspv_wrd_t N	= A_PTR ? 1 : 0;
		const aclspv_id_t TY_PTR = A_PTR ? T0 : T1;
		aclspv_id_t IDX;
		aclspv_id_t TY_I32;

		TY_RES = TY_PTR;

		/** `n + p` has no add on the pointer side; the step is commutative
		 * only in c, so both are accepted and read the same way. */
		unless(A_PTR || IS_ADD || IS_SUB) {
			const char MSG[] =
				"[carve2::arithmetic] a pointer step takes an integer "
				"on one side and a pointer on the other";

			if(h_ctx->m_diag)
				(void)acldiag_push_msg(
						h_ctx->m_diag
						, ACLSPV_DIAG_CLASS_REJECT
						, ACLSPV_DIAG_SEVERITY_ERR
						, ACLSPV_DIAG_CODE_POINTER_ARITHMETIC
						, (aclspv_diagelm_idx_t)0xFFFFFFFFu
						, MSG
						, (aclspv_wrd_t)(sizeof(MSG) - 1u));
			_aclctx_err(h_ctx, ACLSPV_COMPILE_REJECT);
			return -1;
		}

		ae2f_ifezerr(TY_I32 = aclty_mk_default(ACLSPV_ID_I32, h_ctx))
			return -1;

		/** the step operand: a literal becomes a constant, a value is cast
		 * to the integer the instruction wants. */
		if(rd_in_extra[N].m_mask_literal & (aclspv_wrd_t)ACLTRL_MASK_LTRL) {
			ae2f_ifezerr(IDX = aclutil_mk_constant_val_id(
						(aclspv_wrd_t)rd_in_extra[N].m_literal.m_wrd
						, h_ctx))
				return -1;
		}
		else {
			acltrl_t LIT = rd_in_extra[N].m_literal;

			ae2f_ifezerr(IDX = rdwr_scale_buf[ACLEXPR_OPBINCFG_END + N])
				return -1;

			switch(aclexpr_arithmetic_cast(
						IDX
						, rd_in_extra[N].m_type_original
						, rd_in_extra[N].m_mask_literal
						, LIT
						, &IDX
						, TY_I32
						, &LIT
						, h_ctx)) {
				case ACLEXPR_RET_SUCCESS:
				case ACLEXPR_RET_SUCCESS_CONSTANT:
				case ACLEXPR_RET_SUCCESS_LITERAL:
					break;

				case ACLEXPR_RET_NOT_THE_CASE:
				case ACLEXPR_RET_FAILURE:
				default: {
					const char MSG[] =
						"[carve2::arithmetic] the step operand is not an "
						"integer this instruction can take";

					if(h_ctx->m_diag)
						(void)acldiag_push_msg(
								h_ctx->m_diag
								, ACLSPV_DIAG_CLASS_REJECT
								, ACLSPV_DIAG_SEVERITY_ERR
								, ACLSPV_DIAG_CODE_POINTER_ARITHMETIC
								, (aclspv_diagelm_idx_t)0xFFFFFFFFu
								, MSG
								, (aclspv_wrd_t)(sizeof(MSG) - 1u));
					_aclctx_err(h_ctx, ACLSPV_COMPILE_REJECT);
					return -1;
				}
			}
		}

		/** `p - n` steps the other way: negate, then step. */
		if(IS_SUB) {
			ae2f_ifezerr(IDX = aclcur_cfg_op1(
						0, SpvOpSNegate, TY_I32, IDX, h_ctx))
				return -1;
		}

		ae2f_ifezerr(ID = aclcur_cfg_op2(
					0
					, SpvOpPtrAccessChain
					, TY_PTR
					, rdwr_scale_buf[ACLEXPR_OPBINCFG_END + P]
					, IDX
					, h_ctx))
			return -1;
	}

	/** `p += n`: the same store-back every compound arithmetic uses. */
	if(c_is_assign) {
		ae2f_ifezerr(aclexpr_lvalue_storeback(
					&rdwr_extra[0]
					, ID
					, h_ctx
					, "[carve2::arithmetic] the pointer store back failed"))
			return -1;
	}

	rdwr_scale_buf[ACLEXPR_OPBINCFG_RESID]	= *r_id = ID;
	rdwr_extra[0].m_type_original	= TY_RES;
	rdwr_extra[0].m_mask_literal	= ACLTRL_MASK_RT;

	return 1;
}

	aclspv_bool_t aclexpr_carve2_arithmetic(
			struct aclexpr_visit_data	ae2fcc_arg_sarr_restrict(rdwr_data, 1),
			aclspv_wrd_t			ae2fcc_arg_sarr_restrict(r_prv_idval, 1),
			aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_prv_extra, 1),
			aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + 2),
			aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_lst_extra, 2),
			acltrl_t			ae2fcc_arg_sarr_restrict(r_ltrl, 1)
			) 
{
	/** pointer arithmetic (`p + n`, `p - n`, `p += n`, `p -= n`, `p - q`):
	 * a fatal error in the logical addressing model, where a pointer is a
	 * plain id with no address to offset. the ACLTY_PTR operand test keeps
	 * ordinary integer / float arithmetic untouched, and the check is
	 * gated on the logical flag alone so physical addressing keeps it. */
	if(aclexpr_ptr_arith_fatal(rdwr_lst_extra[0].m_type_original, CTX(rdwr_data))
			|| aclexpr_ptr_arith_fatal(rdwr_lst_extra[1].m_type_original, CTX(rdwr_data)))
		return ACLEXPR_CARVE_NO;

	/** a PHYSICAL model spells the step; a LOGICAL one refused it above. */
	{
		const int P = s_ptr_arith(
				rdwr_lst_scale_buf
				, rdwr_lst_extra
				, r_prv_idval
				, s_is_assign(rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_OPCODE])
				, CTX(rdwr_data));

		if(P) {
			*rdwr_prv_extra = rdwr_lst_extra[0];
			return P > 0 ? ACLEXPR_CARVE_OK : ACLEXPR_CARVE_NO;
		}
	}

	rdwr_prv_extra->m_type_original = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID] = s_decide_cast(
			rdwr_lst_extra[0].m_type_original
			, rdwr_lst_extra[1].m_type_original
			, CTX(rdwr_data)
			);

	rdwr_prv_extra->m_mask_literal = rdwr_lst_extra[0].m_mask_literal & rdwr_lst_extra[1].m_mask_literal;


	ae2f_ifezerr(rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID]) {
		err_puts("[carve2::arithmetic] no result type");
		err_prefix(0);
		err_call((void), fprintf(stderr, "[carve2::arithmetic] opcode: %u %u\n"
					, (unsigned)rdwr_lst_extra[0].m_type_original
					, (unsigned)rdwr_lst_extra[1].m_type_original));
		return ACLEXPR_CARVE_NO;
	}

	rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESID]	= *r_prv_idval = CTX(rdwr_data)->m_id++;

#define	OPITER(NUM_OPRND) \
	{										\
		{	\
			const acltrl_t OLD_LITERAL = rdwr_lst_extra[NUM_OPRND].m_literal;			\
			aclspv_id_t OLD_ID 									\
			= rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + NUM_OPRND];					\
			rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + NUM_OPRND] = CTX(rdwr_data)->m_id++;		\
			\
			dbg_prefix(a);										\
			dbg_call((void), fprintf(stderr, "ARITHMETIC CAST ON LOOP[%u]: %u %u\n"			\
						, NUM_OPRND							\
						, OLD_ID, rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + NUM_OPRND]	\
						));								\
			\
			switch(aclexpr_arithmetic_cast(								\
						OLD_ID								\
						, rdwr_lst_extra[NUM_OPRND].m_type_original			\
						, rdwr_lst_extra[NUM_OPRND].m_mask_literal			\
						, OLD_LITERAL							\
						, &rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + NUM_OPRND]		\
						, rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID]			\
						, &rdwr_lst_extra[NUM_OPRND].m_literal				\
						, CTX(rdwr_data)						\
						))								\
			{											\
				default:									\
				case ACLEXPR_RET_FAILURE:								\
				case ACLEXPR_RET_NOT_THE_CASE:							\
														err_puts("[carve2::arithmetic_cast] OPITER"); return ACLEXPR_CARVE_NO;							\
				\
				case ACLEXPR_RET_SUCCESS:								\
															rdwr_prv_extra->m_mask_literal &= 0;			\
				ae2f_fallthrough;							\
				case ACLEXPR_RET_SUCCESS_CONSTANT:						\
														rdwr_prv_extra->m_mask_literal &= 1;			\
				ae2f_fallthrough;							\
				case ACLEXPR_RET_SUCCESS_LITERAL:							\
															break;									\
			}											\
		}	\
		\
		dbg_prefix(i);											\
		dbg_call((void), fprintf(stderr, "deepbin2-%u[%u]{%u} and literal mask %p [%u]{%u}\n"		\
					, NUM_OPRND	\
					, *r_prv_idval, rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + NUM_OPRND]	\
					, (void*)&rdwr_lst_extra[NUM_OPRND].m_mask_literal				\
					, rdwr_lst_extra[NUM_OPRND].m_mask_literal					\
					, rdwr_prv_extra->m_mask_literal					\
					));										\
	}

	OPITER(1u);
	OPITER(0u);

	return aclexpr_carve2_arithmetic_do(
			r_ltrl, rdwr_prv_extra
			, r_prv_idval, rdwr_lst_extra
			, rdwr_lst_scale_buf, rdwr_data->m_ctx
			);
}
