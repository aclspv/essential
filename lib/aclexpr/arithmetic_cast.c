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

#include <ae2f/pat/dbg.h>
#include <ae2f/cc/arg_sarr.h>

#include <aclutil/wrdemit.h>

#include <aclty.h>
#include <aclty/simd/cls.h>
#include <aclval.h>
#include <aclval/nil.h>
#include <aclexpr.h>
#include <aclconst/specop.h>
#include <aclcur/common.h>
#include <aclcur/op.h>

#include <acltrl/f16.h>
#include <acltrl/bf16.h>
#include <acltrl/f4.h>
#include <acltrl/f6.h>
#include <acltrl/f8.h>

#include <aclctx/id.h>
#include <aclctx/err.h>

#include <aclutil/emitx.h>

/** decode a narrow float literal (16/8/4-bit, stored in the low bits of
 * `m_u64`) into a host float. */
static float s_literal_flt16_to_f32(
		const aclty_id_t	c_ty,
		const acltrl_t		c_literal
		) {
	const aclspv_wrd_t	BITS = (aclspv_wrd_t)(c_literal.m_u64 & 0xFFFFu);

	(void)BITS;

	switch(c_ty) {
#if	__ACLSPV_SCLR_F16
		case ACLSPV_ID_F16:
			return acltrl_f16_to_f32(BITS);
#endif
#if	__ACLSPV_SCLR_BF16
		case ACLSPV_ID_BF16:
			return acltrl_bf16_to_f32(BITS);
#endif
#if	__ACLSPV_SCLR_F4_E2M1
		case ACLSPV_ID_F4_E2M1:
			return acltrl_f4_e2m1_to_f32(BITS & 0xFu);
#endif
#if	__ACLSPV_SCLR_F6_E2M3
		case ACLSPV_ID_F6_E2M3:
			return acltrl_f6_e2m3_to_f32(BITS & 0x3Fu);
#endif
#if	__ACLSPV_SCLR_F6_E3M2
		case ACLSPV_ID_F6_E3M2:
			return acltrl_f6_e3m2_to_f32(BITS & 0x3Fu);
#endif
#if	__ACLSPV_SCLR_F8_E4M3
		case ACLSPV_ID_F8_E4M3:
			return acltrl_f8_e4m3_to_f32(BITS & 0xFFu);
#endif
#if	__ACLSPV_SCLR_F8_E5M2
		case ACLSPV_ID_F8_E5M2:
			return acltrl_f8_e5m2_to_f32(BITS & 0xFFu);
#endif
#if	__ACLSPV_SCLR_F8_E8M0
		case ACLSPV_ID_F8_E8M0:
			return acltrl_f8_e8m0_to_f32(BITS & 0xFFu);
#endif
		default:
			return c_literal.m_flt;
	}
}

/** encode a host float as the narrow (16/8/4-bit) float encoding of `c_ty`. */
static aclspv_wrd2_t s_literal_flt16_from_f32(
		const aclty_id_t	c_ty,
		const float		c_val
		) {
	(void)c_val;

	switch(c_ty) {
#if	__ACLSPV_SCLR_F16
		case ACLSPV_ID_F16:
			return (aclspv_wrd2_t)acltrl_f32_to_f16(c_val);
#endif
#if	__ACLSPV_SCLR_BF16
		case ACLSPV_ID_BF16:
			return (aclspv_wrd2_t)acltrl_f32_to_bf16(c_val);
#endif
#if	__ACLSPV_SCLR_F4_E2M1
		case ACLSPV_ID_F4_E2M1:
			return (aclspv_wrd2_t)acltrl_f32_to_f4_e2m1(c_val);
#endif
#if	__ACLSPV_SCLR_F6_E2M3
		case ACLSPV_ID_F6_E2M3:
			return (aclspv_wrd2_t)acltrl_f32_to_f6_e2m3(c_val);
#endif
#if	__ACLSPV_SCLR_F6_E3M2
		case ACLSPV_ID_F6_E3M2:
			return (aclspv_wrd2_t)acltrl_f32_to_f6_e3m2(c_val);
#endif
#if	__ACLSPV_SCLR_F8_E4M3
		case ACLSPV_ID_F8_E4M3:
			return (aclspv_wrd2_t)acltrl_f32_to_f8_e4m3(c_val);
#endif
#if	__ACLSPV_SCLR_F8_E5M2
		case ACLSPV_ID_F8_E5M2:
			return (aclspv_wrd2_t)acltrl_f32_to_f8_e5m2(c_val);
#endif
#if	__ACLSPV_SCLR_F8_E8M0
		case ACLSPV_ID_F8_E8M0:
			return (aclspv_wrd2_t)acltrl_f32_to_f8_e8m0(c_val);
#endif
		default:
			return 0;
	}
}

/** c_old_type and c_new_type's shape MUST BE SAME */
static enum ACLEXPR_RET_ s_cast_arithmetic(
		const aclspv_vid_t	c_old_id,
		const aclty_id_t	c_old_type,
		const acltrl_mask_t	c_flag_literal,
		aclspv_id_t			ae2fcc_arg_sarr_restrict(r_newid, 1),
		aclspv_id_t				c_new_type,
		const h_aclspv_ctx_t			h_ctx
		)
{
	ae2fpat_assertassume(h_ctx);

	/** same type; a conversion is meaningless and `FConvert` would even be invalid. */
	if(c_old_type == c_new_type) {
		*r_newid = c_old_id;

		if(c_flag_literal & ACLTRL_LTRL)
			return ACLEXPR_RET_SUCCESS_LITERAL;

		return (c_flag_literal & ACLTRL_CONST)
			? ACLEXPR_RET_SUCCESS_CONSTANT
			: ACLEXPR_RET_SUCCESS;
	}

	/** two are float */
	if (aclty_is_simd_flt(c_old_type, h_ctx) && aclty_is_simd_flt(c_new_type, h_ctx)) {
		if(c_flag_literal & ACLTRL_CONST) {
			aclspv_wrd_t buf[5];
			buf[0] = aclspv_opcode_to_wrd(SpvOpSpecConstantOp, 4);
			buf[1] = c_new_type;
			buf[3] = SpvOpFConvert;
			buf[4] = c_old_id;

			ae2f_ifezerr(*r_newid = aclconst_specop(
						&buf[0]
						, 5, h_ctx)) {
				return ACLEXPR_RET_FAILURE;
			}

			return ACLEXPR_RET_SUCCESS_CONSTANT;
		} else {
			ae2f_ifezerr(*r_newid = aclcur_cfg_op1(
						aclctx_newid(h_ctx)
					, SpvOpFConvert
					, c_new_type
					, c_old_id
					, h_ctx
					))
				return ACLEXPR_RET_FAILURE;
			return ACLEXPR_RET_SUCCESS;
		}
	}


	if (aclty_is_simd_int(c_old_type, h_ctx) && aclty_is_simd_int(c_new_type, h_ctx)) {
		const aclspv_wrd_t
			OPCODE = aclty_is_simd_uint(c_new_type, h_ctx) ? SpvOpUConvert : SpvOpSConvert;

		unless(aclty_get_simd_sclr_width(c_old_type, h_ctx) != aclty_get_simd_sclr_width(c_new_type, h_ctx)) {
			const aclspv_id_t	VAL_ZERO = aclval_cfg_nil(c_old_type, h_ctx); 

			ae2f_ifezerr(VAL_ZERO) {
				err_puts("val_zero\n");
				return ACLEXPR_RET_FAILURE;
			}

			if(c_flag_literal & ACLTRL_CONST) {
				aclspv_wrd_t buf[6];
				buf[0] = aclspv_opcode_to_wrd(SpvOpSpecConstantOp, 5);
				buf[1] = c_new_type;
				buf[3] = SpvOpBitwiseOr;
				buf[4] = c_old_id;
				buf[5] = VAL_ZERO;

				ae2f_ifezerr(*r_newid = aclconst_specop(buf, 6, h_ctx)) {
					return ACLEXPR_RET_FAILURE;
				}

				return ACLEXPR_RET_SUCCESS_CONSTANT;
			} else {
				ae2f_ifezerr(*r_newid = aclcur_cfg_op2(
							aclctx_newid(h_ctx)
							, SpvOpBitwiseOr
							, c_new_type
							, c_old_id
							, VAL_ZERO
							, h_ctx
							))
					return ACLEXPR_RET_FAILURE;
				return ACLEXPR_RET_SUCCESS;
			}

			ae2f_unreachable();
		}

		if(c_flag_literal & ACLTRL_CONST) {
			aclspv_wrd_t buf[5];
			buf[0] = aclspv_opcode_to_wrd(SpvOpSpecConstantOp, 4);
			buf[1] = c_new_type;
			buf[3] = OPCODE;
			buf[4] = c_old_id;

			ae2f_ifezerr(*r_newid = aclconst_specop(buf, 5, h_ctx))
				return ACLEXPR_RET_FAILURE;

			return ACLEXPR_RET_SUCCESS_CONSTANT;
		} else {
			ae2f_ifezerr(*r_newid = aclcur_cfg_op1(
						aclctx_newid(h_ctx)
						, (enum SpvOp_)OPCODE
						, c_new_type
						, c_old_id
						, h_ctx
						))
				return ACLEXPR_RET_FAILURE;
			return ACLEXPR_RET_SUCCESS;
		}

		ae2f_unreachable();
	}

	if(aclty_get_simd_sclr(c_new_type, h_ctx) == ACLSPV_ID_BOOL 
			&& (aclty_is_simd_int(c_old_type, h_ctx) || aclty_is_simd_flt(c_old_type, h_ctx))) {
		aclspv_id_t	V0 = aclval_cfg_nil(c_old_type, h_ctx);
		aclspv_wrd_t	OPCODE = aclty_is_simd_int(c_old_type, h_ctx)
			? SpvOpINotEqual : SpvOpFOrdNotEqual;

		ae2f_ifezerr(V0)
			return ACLEXPR_RET_FAILURE;

		if(c_flag_literal & ACLTRL_CONST) {
			aclspv_wrd_t buf[6];
			buf[0] = aclspv_opcode_to_wrd(SpvOpSpecConstantOp, 5);
			buf[1] = c_new_type;

			buf[3] = OPCODE;
			buf[4] = c_old_id;
			buf[5] = V0;

			ae2f_ifezerr(aclconst_specop(buf, 6, h_ctx))
				return ACLEXPR_RET_FAILURE;

			return ACLEXPR_RET_SUCCESS_CONSTANT;
		} else {
			ae2f_ifezerr(*r_newid = aclcur_cfg_op2(
						aclctx_newid(h_ctx)
						, (enum SpvOp_)OPCODE
						, c_new_type
						, c_old_id
						, V0
						, h_ctx
						))
				return ACLEXPR_RET_FAILURE;
			return ACLEXPR_RET_SUCCESS;
		}
	}

	if((aclty_is_simd_int(c_new_type, h_ctx)) &&  aclty_get_simd_sclr(c_old_type, h_ctx) == ACLSPV_ID_BOOL) {
		aclspv_id_t		V0, V1, V1_CLS;

		ae2f_ifezerr(V0 = aclval_cfg_nil(c_new_type, h_ctx))
			return ACLEXPR_RET_FAILURE;

		ae2f_ifezerr(V1_CLS = aclval_cfg_by_enum(
					1
					, h_ctx
					, (enum ACLSPV_ID_) aclty_get_simd_sclr(c_new_type, h_ctx)))
			return ACLEXPR_RET_FAILURE;

		/**
		 * when `c_new_type` is a scalar, `V1` is already shaped like the
		 * result and `aclty_simd_broadcast` would fail explicitly (it rejects
		 * scalar target types). `OpSelect` accepts a scalar bool condition
		 * with scalar operands, so the broadcast is only needed for vectors.
		 */
		if(aclty_is_sclr(c_new_type)) {
			V1 = V1_CLS;
		} else {
			ae2f_ifezerr(V1 = aclty_simd_broadcast(V1_CLS, c_new_type, ACLTRL_CONST, h_ctx))
				return ACLEXPR_RET_FAILURE;
		}

		if(c_flag_literal & ACLTRL_CONST) {
			aclspv_wrd_t buf[7];
			buf[0] = aclspv_opcode_to_wrd(SpvOpSpecConstantOp, 6);
			buf[1] = c_new_type;

			buf[3] = SpvOpSelect;
			buf[4] = c_old_id;
			buf[5] = V1;
			buf[6] = V0;


			ae2f_ifezerr(*r_newid = aclconst_specop(buf, 7, h_ctx))
				return ACLEXPR_RET_FAILURE;

			return ACLEXPR_RET_SUCCESS_CONSTANT;
		} else {
			ae2f_expected_but_else(*r_newid = aclcur_cfg_op3(
						aclctx_newid(h_ctx)
						, SpvOpSelect
						, c_new_type
						, c_old_id
						, V1, V0
						, h_ctx
						))
				return ACLEXPR_RET_FAILURE;
			return ACLEXPR_RET_SUCCESS;
		}
	}

	/** TWO ARE DIFFERENT */
	if(aclty_is_simd_flt(c_new_type, h_ctx)) {
		ae2f_expected_but_else(*r_newid = aclcur_cfg_op1(
					aclctx_newid(h_ctx)
					, SpvOpConvertSToF
					, c_new_type
					, c_old_id
					, h_ctx
					))
			return ACLEXPR_RET_FAILURE;

		return ACLEXPR_RET_SUCCESS;
	}

	if(aclty_is_simd_int(c_new_type, h_ctx)) {
		ae2f_expected_but_else(*r_newid = aclcur_cfg_op1(
					aclctx_newid(h_ctx)
					, SpvOpConvertFToS
					, c_new_type
					, c_old_id
					, h_ctx
					))
			return ACLEXPR_RET_FAILURE;

		return ACLEXPR_RET_SUCCESS;
	}

	return ACLEXPR_RET_NOT_THE_CASE;
}

enum ACLEXPR_RET_ aclexpr_arithmetic_cast_non_literal(
		const aclspv_vid_t	c_old_id,
		const aclty_id_t	c_old_type,
		const acltrl_mask_t	c_flag_literal,
		aclspv_vid_t* ae2f_restrict		r_newid,
		aclty_id_t				c_new_type,
		const h_aclspv_ctx_t			h_ctx
		) {
	if(aclty_simd_chxg_sclr(
				c_old_type
				, aclty_get_simd_sclr(c_new_type, h_ctx)
				, h_ctx) == c_new_type) {
		return s_cast_arithmetic(c_old_id, c_old_type, c_flag_literal, r_newid, c_new_type, h_ctx);
	}

	ae2f_ifneznrm(aclty_is_sclr(c_old_type)) {
		const aclspv_id_t old_ty_shaped = aclty_simd_chxg_sclr(c_new_type, c_old_type, h_ctx);
		return s_cast_arithmetic(
				aclty_simd_broadcast(
					c_old_id
					, old_ty_shaped
					, c_flag_literal
					, h_ctx)
				, old_ty_shaped
				, c_flag_literal & ~(aclspv_wrd_t)ACLTRL_LTRL
				, r_newid
				, c_new_type
				, h_ctx
				);

	} else return ACLEXPR_RET_FAILURE;
}

enum ACLEXPR_RET_ aclexpr_arithmetic_cast_literal(
		const aclty_id_t	c_old_type,
		const acltrl_t	c_old_literal,
		aclspv_vid_t* ae2f_restrict	r_newid,
		aclty_id_t			c_new_type,
		acltrl_t* ae2f_restrict	wr_new_literal_opt,
		const h_aclspv_ctx_t		h_ctx
		) {
	aclexpr_literal	RESULT = c_old_literal;

	dbg_prefix(a);
	dbg_call(fprintf, (
					stderr
					, "Arithmetic cast: literal old[%u] new [%u]\n"
					, c_old_type, c_new_type
				    ));

	ae2f_expected_but_else(aclty_mk_default(c_old_type, h_ctx) 
			&& aclty_mk_default(c_new_type, h_ctx))
		return ACLEXPR_RET_NOT_THE_CASE;

	dbg_puts("start literal cast evaluation");
	if(aclty_is_sclr_flt(c_old_type) && aclty_is_sclr_int(c_new_type)) {
		dbg_puts(("Cast (float -> int)"));
		switch(aclty_get_sclr_width(c_old_type)) {
			case 64:
				dbg_prefix();
				dbg_call(fprintf, (stderr, "Cast from literal(double): %f\n", (double)c_old_literal.m_dbl));
				RESULT.m_api_intmax = (imax)c_old_literal.m_dbl;
				break;
			case 32:
				dbg_prefix();
				dbg_call(fprintf, (stderr, "Cast from literal(float): %f\n", (double)c_old_literal.m_flt));
				RESULT.m_api_intmax = (imax)c_old_literal.m_flt;
				break;
			case 16:
#if	__ACLSPV_SCLR_F8_E4M3 || __ACLSPV_SCLR_F8_E5M2 || __ACLSPV_SCLR_F8_E8M0
			case 8:
#endif
#if	__ACLSPV_SCLR_F6_E2M3 || __ACLSPV_SCLR_F6_E3M2
			case 6:
#endif
#if	__ACLSPV_SCLR_F4_E2M1
			case 4:
#endif
				{
					const float FLT = s_literal_flt16_to_f32(
							c_old_type
							, c_old_literal);

					dbg_prefix();
					dbg_call(fprintf, (stderr, "Cast from literal(flt16): %f\n"
								, (double)FLT));
					RESULT.m_api_intmax = (imax)FLT;
				}
				break;
			default:
				ae2fpat_assertassume(0 && "unknown float bit-width");
				return ACLEXPR_RET_FAILURE;
		}

		dbg_prefix();
		dbg_call(fprintf, (stderr, "Result literal(intmax): %ld\n", (long)RESULT.m_api_intmax));
	}
	else if(aclty_is_sclr_int(c_old_type) && aclty_is_sclr_flt(c_new_type)) {
		dbg_prefix(a);
		dbg_call((void), (fprintf(stderr, "Cast (int -> float): %ld\n", (long)c_old_literal.m_api_intmax)));
		switch(aclty_get_sclr_width(c_new_type)) {

			case 64:
				RESULT.m_dbl = (double)c_old_literal.m_api_intmax;
				dbg_prefix();
				dbg_call(fprintf, (stderr, "Literal result(double): %f\n", (double)RESULT.m_dbl));
				break;
			case 32:
				RESULT.m_flt = (float)c_old_literal.m_api_intmax;
				dbg_prefix();
				dbg_call(fprintf, (stderr, "Literal result(float): %f\n", (double)RESULT.m_flt));
				break;

			case 16:
#if	__ACLSPV_SCLR_F8_E4M3 || __ACLSPV_SCLR_F8_E5M2 || __ACLSPV_SCLR_F8_E8M0
			case 8:
#endif
#if	__ACLSPV_SCLR_F6_E2M3 || __ACLSPV_SCLR_F6_E3M2
			case 6:
#endif
#if	__ACLSPV_SCLR_F4_E2M1
			case 4:
#endif
				RESULT.m_u64 = s_literal_flt16_from_f32(
						c_new_type
						, (float)c_old_literal.m_api_intmax);
				dbg_prefix();
				dbg_call(fprintf, (stderr, "Literal result(flt16): %f\n"
							, (double)s_literal_flt16_to_f32(
								c_new_type
								, RESULT)));
				break;

			default:
				ae2fpat_assertassume(0 && "unknown float bit-width");
				return ACLEXPR_RET_FAILURE;
		}
	}

	else if(aclty_is_sclr_flt(c_old_type) && aclty_is_sclr_flt(c_new_type) && c_old_type != c_new_type) {
		const unsigned	OLD_WIDTH = (unsigned)aclty_get_sclr_width(c_old_type);
		/** decode the source into a host float once; `s_literal_flt16_to_f32`
		 * passes a 32-bit value through unchanged. */
		const float	OLD_F32 = (OLD_WIDTH == 64)
			? (float)c_old_literal.m_dbl
			: s_literal_flt16_to_f32(c_old_type, c_old_literal);

		dbg_puts("two are float");
		switch(aclty_get_sclr_width(c_new_type)) {
			case 64:
				RESULT.m_dbl = (double)OLD_F32;
				break;

			case 32:
				RESULT.m_flt = OLD_F32;
				break;

			case 16:
#if	__ACLSPV_SCLR_F8_E4M3 || __ACLSPV_SCLR_F8_E5M2 || __ACLSPV_SCLR_F8_E8M0
			case 8:
#endif
#if	__ACLSPV_SCLR_F6_E2M3 || __ACLSPV_SCLR_F6_E3M2
			case 6:
#endif
#if	__ACLSPV_SCLR_F4_E2M1
			case 4:
#endif
				RESULT.m_u64 = s_literal_flt16_from_f32(c_new_type, OLD_F32);
				break;

			default:
				ae2fpat_assertassume(0 && "unknown float bit-width");
				return ACLEXPR_RET_FAILURE;
		}
	}
	else if(aclty_is_sclr_int(c_old_type) && c_new_type == ACLSPV_ID_BOOL) {
		dbg_puts("int -> bool");
		RESULT.m_u64 = !!c_old_literal.m_api_uintmax;
		*r_newid = aclval_cfg_bool((aclspv_bool_t)RESULT.m_u64, h_ctx);
		if(wr_new_literal_opt) *wr_new_literal_opt = RESULT;
		return ACLEXPR_RET_SUCCESS_LITERAL;
	} else if(aclty_is_sclr_flt(c_old_type) && c_new_type == ACLSPV_ID_BOOL) {
		dbg_puts("float -> bool");
		switch(aclty_get_sclr_width(c_old_type)) {
			case 64:
				RESULT.m_api_int = !!(i64_least)c_old_literal.m_dbl;
				break;
			case 32:
				RESULT.m_api_int = !!(i32_least)c_old_literal.m_flt;
				break;
#if	__ACLSPV_SCLR_F8_E4M3 || __ACLSPV_SCLR_F8_E5M2 || __ACLSPV_SCLR_F8_E8M0
			case 8:
				RESULT.m_api_int = !!(i32_least)s_literal_flt16_to_f32(
						c_old_type
						, c_old_literal);
				break;
#endif
#if	__ACLSPV_SCLR_F4_E2M1
			case 4:
				RESULT.m_api_int = !!(i32_least)s_literal_flt16_to_f32(
						c_old_type
						, c_old_literal);
				break;
#endif
#if	__ACLSPV_SCLR_F6_E2M3 || __ACLSPV_SCLR_F6_E3M2
			case 6:
				RESULT.m_api_int = !!(i32_least)s_literal_flt16_to_f32(
						c_old_type
						, c_old_literal);
				break;
#endif
			default:
				return ACLEXPR_RET_NOT_THE_CASE;
		}

		*r_newid = aclval_cfg_bool((aclspv_bool_t)RESULT.m_u64, h_ctx);
		RESULT.m_u64 = !!c_old_literal.m_api_uintmax;
		if(wr_new_literal_opt) *wr_new_literal_opt = RESULT;
		return ACLEXPR_RET_SUCCESS_LITERAL;
	} else if (aclty_is_sclr_int(c_new_type) && c_old_type == ACLSPV_ID_BOOL) {
		dbg_puts("bool -> int");
		RESULT.m_api_uintmax = c_old_literal.m_api_uintmax;
		*r_newid = aclval_cfg_by_enum(
				RESULT.m_api_uintmax = c_old_literal.m_api_uintmax
				, h_ctx
				, (enum ACLSPV_ID_) c_new_type
				);
		if(wr_new_literal_opt) *wr_new_literal_opt = RESULT;
		return ACLEXPR_RET_SUCCESS_LITERAL;
	} else if (aclty_is_sclr_flt(c_new_type) && c_old_type == ACLSPV_ID_BOOL) {
		dbg_puts("bool -> float");
		switch(aclty_get_sclr_width(c_old_type)) {
			case 64:
				RESULT.m_dbl = (double)(c_old_literal.m_api_uintmax);
				break;
			case 32:
				RESULT.m_flt = (float)(c_old_literal.m_api_uintmax);
				break;
			default:
				return ACLEXPR_RET_FAILURE;
		}

		if(wr_new_literal_opt) *wr_new_literal_opt = RESULT;
		*r_newid = aclval_cfg_by_enum(
				RESULT.m_api_uintmax
				, h_ctx
				, (enum ACLSPV_ID_) c_new_type);
		return ACLEXPR_RET_SUCCESS_LITERAL;
	}

	if(wr_new_literal_opt) *wr_new_literal_opt = RESULT;

	switch(c_new_type) {
		aclspv_id_t	ID_RET;

		/** an integer literal's own SIGN is part of the constant's type:
		 * `1` is `OpConstant %int`, while storing it into `unsigned`
		 * storage needs `OpConstant %uint`. the value alone does not say
		 * which, so the target enum id picks the type — and aclval's
		 * per-type cache keeps `%int 1` and `%uint 1` two distinct ids.
		 * (a signed-only construction made them the SAME id, so the
		 * cast changed the claimed type but not the node, and the store
		 * layer's exact-type check then rejected the store.) */
		case ACLSPV_ID_U8:
		case ACLSPV_ID_I8:
		case ACLSPV_ID_U16:
		case ACLSPV_ID_I16:
		case ACLSPV_ID_U32:
		case ACLSPV_ID_I32:
		case ACLSPV_ID_U64:
		case ACLSPV_ID_I64:
		ae2f_expected_but_else(ID_RET = aclval_cfg_by_enum(
					RESULT.m_api_uintmax
					, h_ctx
					, (enum ACLSPV_ID_) c_new_type)) return ACLEXPR_RET_FAILURE;

		*r_newid = ID_RET;
		return ACLEXPR_RET_SUCCESS_LITERAL;

#if	__ACLSPV_SCLR_F4_E2M1
		case ACLSPV_ID_F4_E2M1:
		ae2f_expected_but_else(ID_RET = aclval_cfg_f4_e2m1_bits(
					(aclspv_wrd_t)(RESULT.m_u64 & 0xFu)
					, h_ctx)) return ACLEXPR_RET_FAILURE;

		*r_newid = ID_RET;
		return ACLEXPR_RET_SUCCESS_LITERAL;
#endif

#if	__ACLSPV_SCLR_F6_E2M3
		case ACLSPV_ID_F6_E2M3:
		ae2f_expected_but_else(ID_RET = aclval_cfg_f6_e2m3_bits(
					(aclspv_wrd_t)(RESULT.m_u64 & 0x3Fu)
					, h_ctx)) return ACLEXPR_RET_FAILURE;

		*r_newid = ID_RET;
		return ACLEXPR_RET_SUCCESS_LITERAL;
#endif

#if	__ACLSPV_SCLR_F6_E3M2
		case ACLSPV_ID_F6_E3M2:
		ae2f_expected_but_else(ID_RET = aclval_cfg_f6_e3m2_bits(
					(aclspv_wrd_t)(RESULT.m_u64 & 0x3Fu)
					, h_ctx)) return ACLEXPR_RET_FAILURE;

		*r_newid = ID_RET;
		return ACLEXPR_RET_SUCCESS_LITERAL;
#endif

#if	__ACLSPV_SCLR_F8_E4M3
		case ACLSPV_ID_F8_E4M3:
		ae2f_expected_but_else(ID_RET = aclval_cfg_f8_e4m3_bits(
					(aclspv_wrd_t)(RESULT.m_u64 & 0xFFu)
					, h_ctx)) return ACLEXPR_RET_FAILURE;

		*r_newid = ID_RET;
		return ACLEXPR_RET_SUCCESS_LITERAL;
#endif

#if	__ACLSPV_SCLR_F8_E5M2
		case ACLSPV_ID_F8_E5M2:
		ae2f_expected_but_else(ID_RET = aclval_cfg_f8_e5m2_bits(
					(aclspv_wrd_t)(RESULT.m_u64 & 0xFFu)
					, h_ctx)) return ACLEXPR_RET_FAILURE;

		*r_newid = ID_RET;
		return ACLEXPR_RET_SUCCESS_LITERAL;
#endif

#if	__ACLSPV_SCLR_F8_E8M0
		case ACLSPV_ID_F8_E8M0:
		ae2f_expected_but_else(ID_RET = aclval_cfg_f8_e8m0_bits(
					(aclspv_wrd_t)(RESULT.m_u64 & 0xFFu)
					, h_ctx)) return ACLEXPR_RET_FAILURE;

		*r_newid = ID_RET;
		return ACLEXPR_RET_SUCCESS_LITERAL;
#endif

#if	__ACLSPV_SCLR_F16
		case ACLSPV_ID_F16:
		ae2f_expected_but_else(ID_RET = aclval_cfg_f16_bits(
					(aclspv_wrd_t)(RESULT.m_u64 & 0xFFFFu)
					, h_ctx)) return ACLEXPR_RET_FAILURE;

		*r_newid = ID_RET;
		return ACLEXPR_RET_SUCCESS_LITERAL;
#endif

#if	__ACLSPV_SCLR_BF16
		case ACLSPV_ID_BF16:
		ae2f_expected_but_else(ID_RET = aclval_cfg_bf16_bits(
					(aclspv_wrd_t)(RESULT.m_u64 & 0xFFFFu)
					, h_ctx)) return ACLEXPR_RET_FAILURE;

		*r_newid = ID_RET;
		return ACLEXPR_RET_SUCCESS_LITERAL;
#endif

		case ACLSPV_ID_F32:
		ae2f_expected_but_else(ID_RET = aclval_cfg_f32(
					RESULT.m_flt
					, h_ctx)) return ACLEXPR_RET_FAILURE;

		*r_newid = ID_RET;
		return ACLEXPR_RET_SUCCESS_LITERAL;
		case ACLSPV_ID_F64:
		ae2f_expected_but_else(ID_RET = aclval_cfg_f64(
					RESULT.m_dbl
					, h_ctx)) return ACLEXPR_RET_FAILURE;
		*r_newid = ID_RET;
		return ACLEXPR_RET_SUCCESS_LITERAL;

		case ACLSPV_ID_BOOL:
		ae2f_ifezerr(ID_RET = aclval_cfg_bool((aclspv_wrd_t)!!RESULT.m_api_uintmax, h_ctx))
			return ACLEXPR_RET_FAILURE;

		*r_newid = ID_RET;
		return ACLEXPR_RET_SUCCESS_LITERAL;

		default:
		err_prefix();
		err_call((void), fprintf(stderr, "Type not found %u\n", (unsigned)c_new_type));
		return ACLEXPR_RET_FAILURE;
	}

	ae2f_unreachable();

}

/** a scalar or a vector converts to a matrix along the diagonal.
 *
 * entry (i, i) of the result is component i of the source; every other entry
 * is zero. a source with fewer components than the matrix has rows leaves the
 * remaining diagonal entries zero.
 *
 * the value is built from OpConstantNull plus one OpCompositeInsert per
 * diagonal entry, so the shape of the instruction stream follows the
 * diagonal only — the off-diagonal zeros are the null the inserts start from.
 * */
static enum ACLEXPR_RET_ s_cast_to_mat(
		const aclspv_vid_t	c_old_id,
		const aclty_id_t	c_old_type,
		const acltrl_mask_t	c_flag_literal,
		const acltrl_t		c_old_literal,
		aclspv_vid_t* ae2f_restrict r_newid,
		const aclty_id_t	c_new_type,
		const h_aclspv_ctx_t	h_ctx
		) {
	const aclty_t* ae2f_restrict	P_MAT	= aclty_find(c_new_type, h_ctx);
	const aclspv_id_t		TY_SCLR	= P_MAT->m_info.m_mat.m_type;
	const aclspv_wrd_t		NUM_ROW	= P_MAT->m_info.m_mat.m_num_rows;
	const aclspv_wrd_t		NUM_COL	= P_MAT->m_info.m_mat.m_num_cols;
	aclspv_id_t			TY_COL;
	aclspv_id_t			SRC;
	aclspv_id_t			SRC_TY;
	aclspv_id_t			MAT;
	aclspv_wrd_t			i;
	aclspv_wrd_t			NUM_DIAG;

	/** the source: a literal is materialised, so the diagonal is built from
	 * one runtime value either way. */
	if(c_flag_literal & (acltrl_mask_t)ACLTRL_LTRL) {
		SRC_TY = aclty_get_simd_sclr(c_old_type, h_ctx);

		ae2f_ifezerr(SRC = aclval_cfg_by_enum(
					c_old_literal.m_api_uintmax
					, h_ctx
					, (enum ACLSPV_ID_)SRC_TY))
			return ACLEXPR_RET_FAILURE;
	} else {
		SRC	= c_old_id;
		SRC_TY	= c_old_type;
	}

	ae2f_ifezerr(SRC)
		return ACLEXPR_RET_FAILURE;

	(void)aclty_mk_default(TY_SCLR, h_ctx);

	ae2f_ifezerr(TY_COL = aclty_mk_vec(TY_SCLR, NUM_ROW, h_ctx))
		return ACLEXPR_RET_FAILURE;

	ae2f_ifezerr(MAT = aclval_cfg_nil(c_new_type, h_ctx))
		return ACLEXPR_RET_FAILURE;

	NUM_DIAG = NUM_ROW < NUM_COL ? NUM_ROW : NUM_COL;

	for(i = 0; i < NUM_DIAG; ++i) {
		aclspv_id_t	COMP;
		aclspv_id_t	TY_COMP;
		aclspv_id_t	COL;

		if(aclty_is_sclr((aclty_sclr_t)SRC_TY)) {
			COMP	= SRC;
			TY_COMP	= SRC_TY;
		} else {
			TY_COMP = aclty_simd_elmtype(SRC_TY, h_ctx);

			ae2f_ifezerr(COMP = aclcur_cfg_op1i(
						0
						, SpvOpCompositeExtract
						, TY_COMP
						, SRC
						, i
						, h_ctx))
				return ACLEXPR_RET_FAILURE;
		}

		/** component i must be the matrix component type. */
		if(TY_COMP != TY_SCLR) {
			enum ACLEXPR_RET_ R = aclexpr_arithmetic_cast(
					COMP
					, TY_COMP
					, 0
					, c_old_literal
					, &COMP
					, TY_SCLR
					, 0
					, h_ctx);

			if(R == ACLEXPR_RET_FAILURE || R == ACLEXPR_RET_NOT_THE_CASE)
				return ACLEXPR_RET_FAILURE;
		}

		ae2f_ifezerr(COL = aclval_cfg_nil(TY_COL, h_ctx))
			return ACLEXPR_RET_FAILURE;

		ae2f_ifezerr(COL = aclcur_cfg_op2i(
						0
						, SpvOpCompositeInsert
						, TY_COL
						, COMP
						, COL
						, i
						, h_ctx))
			return ACLEXPR_RET_FAILURE;

		ae2f_ifezerr(MAT = aclcur_cfg_op2i(
						0
						, SpvOpCompositeInsert
						, c_new_type
						, COL
						, MAT
						, i
						, h_ctx))
			return ACLEXPR_RET_FAILURE;
	}

	*r_newid = MAT;
	return ACLEXPR_RET_SUCCESS;
}

enum ACLEXPR_RET_ aclexpr_arithmetic_cast(
		const aclspv_vid_t	c_old_id,
		const aclty_id_t	c_old_type,
		const acltrl_mask_t	c_flag_literal,
		const acltrl_t	c_old_literal,

		aclspv_vid_t* ae2f_restrict	r_newid,
		aclty_id_t		c_new_type,
		acltrl_t* ae2f_restrict r_new_literal_opt,
		const h_aclspv_ctx_t	h_ctx
		)
{
	enum ACLEXPR_RET_	R;
	ae2fpat_assertassume(r_newid);
	ae2fpat_assertassume(h_ctx);

	dbg_puts("aclexpr_arithmetic_cast");

	/** two are same */
	if(c_old_type == c_new_type) {
		const acltrl_mask_t	CND_LIT = c_flag_literal & (acltrl_mask_t)ACLTRL_LTRL;

		dbg_puts("twoaresame");
		*r_newid = c_old_id;

		if(r_new_literal_opt && CND_LIT)
			*r_new_literal_opt = c_old_literal;

		if (CND_LIT) {
			dbg_puts("done");
			return ACLEXPR_RET_SUCCESS_LITERAL;  /** prefer LITERAL so mask stays 0x3; prevents float literal arith from being forced to RT path after clear in carve2_arithmetic_do */
		}

			dbg_puts("done : nonlit");
		return (c_flag_literal & ACLTRL_CONST) ? ACLEXPR_RET_SUCCESS_CONSTANT : ACLEXPR_RET_SUCCESS;
	}

	ae2f_ifezerr(c_old_type) {
		_aclctx_err(h_ctx, ACLSPV_COMPILE_STUPID_NULL);
		return ACLEXPR_RET_FAILURE;
	}

	ae2f_ifezerr(c_new_type) {
		_aclctx_err(h_ctx, ACLSPV_COMPILE_STUPID_NULL);
		return ACLEXPR_RET_FAILURE;
	}

	ae2f_ifezerr(c_old_id) {
		_aclctx_err(h_ctx, ACLSPV_COMPILE_STUPID_NULL);
		return ACLEXPR_RET_FAILURE;
	}

	ae2f_ifnezerr(!aclty_is_simd(c_old_type, h_ctx) || !aclty_is_simd(c_new_type, h_ctx)) {
		/** a matrix target takes a scalar or a vector along its diagonal. */
		const aclty_t* ae2f_restrict P_NEW
			= aclty_find(c_new_type, h_ctx);

		if(P_NEW && P_NEW->m_class == ACLTY_MAT
				&& aclty_is_simd(c_old_type, h_ctx)) {
			enum ACLEXPR_RET_ M = s_cast_to_mat(
					c_old_id
					, c_old_type
					, c_flag_literal
					, c_old_literal
					, r_newid
					, c_new_type
					, h_ctx);

			if(M != ACLEXPR_RET_FAILURE)
				return M;
		}

		warn_puts("no arithmetic");
		return ACLEXPR_RET_NOT_THE_CASE;
	}

	(void)aclty_mk_default(c_new_type, h_ctx);
	(void)aclty_mk_default(c_old_type, h_ctx);

	dbg_prefix();
	dbg_call((void), fprintf(stderr, "[arithmetic_cast] (%u : %u) -> (? : %u)\n"
				, (unsigned) c_old_id
				, (unsigned) c_old_type
				, (unsigned) c_new_type
				));

	return  (R = ((c_flag_literal & ACLTRL_LTRL) ? aclexpr_arithmetic_cast_literal(
					c_old_type
					, c_old_literal
					, r_newid
					, c_new_type
					, r_new_literal_opt
					, h_ctx
					) : ACLEXPR_RET_NOT_THE_CASE)) == ACLEXPR_RET_NOT_THE_CASE
		? aclexpr_arithmetic_cast_non_literal(
				c_old_id
				, c_old_type
				, c_flag_literal, r_newid
				, c_new_type, h_ctx
				) : R;
}
