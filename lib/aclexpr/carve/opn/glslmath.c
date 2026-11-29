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

#include "./glslmath.h"
#include <aclctx/err.h>

#include <aclexpr/carve/util.h>

#include <aclcur/opX.h>
#include <aclutil/extinst.h>
#include <acltrl/f16.h>
#include <acltrl/bf16.h>

#include <aclty.h>

#include <spirv/unified1/GLSL.std.450.h>

#if	__ACLSPV_MATH_LITERAL
#	include <math.h>
#	include <aclval.h>

#if	ae2f_stdc_v < 199900L
#define	sinf(x)		((float)sin((double)x))
#define	cosf(x)		((float)cos((double)x))
#define	tanf(x)		((float)tan((double)x))
#define	floorf(x)	((float)floor((double)x))
#endif

/** a float value split into its host bits. only used to inspect NaN and
 * signed zero without comparing floats for equality. */
union s_glslmath_bits {
	float		m_f;
	aclspv_wrd_t	m_u;
};

static aclspv_bool_t s_is_nan(const float c_x) {
	union s_glslmath_bits U;

	U.m_f = c_x;
	return (aclspv_bool_t)((U.m_u & 0x7F800000u) == 0x7F800000u
			&& (U.m_u & 0x007FFFFFu) != 0);
}

static aclspv_bool_t s_is_zero(const float c_x) {
	union s_glslmath_bits U;

	U.m_f = c_x;
	return (aclspv_bool_t)((U.m_u & 0x7FFFFFFFu) == 0);
}

static aclspv_bool_t s_is_neg_zero(const float c_x) {
	union s_glslmath_bits U;

	U.m_f = c_x;
	return (aclspv_bool_t)((U.m_u & 0x80000000u) != 0);
}

static float s_round_even(const float c_x) {
	const float F = floorf(c_x);
	const float D = c_x - F;
	const float HALF = F * 0.5f;
	const float FLOOR_HALF = floorf(HALF);

	if(D > 0.5f)
		return F + 1.0f;

	if(D < 0.5f)
		return F;

	return ((HALF - FLOOR_HALF) < 0.5f) ? F : F + 1.0f;
}

static float s_round_away(const float c_x) {
	return c_x < 0.0f
		? (float)ceil((double)(c_x - 0.5f))
		: floorf(c_x + 0.5f);
}

static float s_trunc(const float c_x) {
	return c_x < 0.0f
		? (float)ceil((double)c_x)
		: floorf(c_x);
}

static float s_asinh(const float c_x) {
	const double D = (double)c_x;
	const double A = D < 0 ? -D : D;

	return (float)((D < 0 ? -1 : 1) * log(A + sqrt(A * A + 1)));
}

static float s_acosh(const float c_x) {
	const double D = (double)c_x;

	return (float)log(D + sqrt(D * D - 1));
}

static float s_atanh(const float c_x) {
	const double D = (double)c_x;

	return (float)(log((1 + D) / (1 - D)) / 2);
}

static float s_minnum(const float c_x, const float c_y) {
	if(s_is_nan(c_x))
		return c_y;

	if(s_is_nan(c_y))
		return c_x;

	return (c_y < c_x) ? c_y : c_x;
}

static float s_maxnum(const float c_x, const float c_y) {
	if(s_is_nan(c_x))
		return c_y;

	if(s_is_nan(c_y))
		return c_x;

	return (c_x < c_y) ? c_y : c_x;
}

static float s_minimum_num(const float c_x, const float c_y) {
	if(s_is_zero(c_x) && s_is_zero(c_y))
		return s_is_neg_zero(c_x) ? c_x : c_y;

	return s_minnum(c_x, c_y);
}

static float s_maximum_num(const float c_x, const float c_y) {
	if(s_is_zero(c_x) && s_is_zero(c_y))
		return s_is_neg_zero(c_x) ? c_y : c_x;

	return s_maxnum(c_x, c_y);
}

/** host fold for a scalar literal. the arguments are already decoded to f32;
 * an f16 result is encoded back to binary16 by the caller. */
static aclspv_bool_t s_fold(
		const aclspv_wrd_t	c_inst,
		const float*		c_arg,
		float* ae2f_restrict	rw
		) {
	switch(c_inst) {
		case GLSLstd450Round:
			*rw = s_round_away(c_arg[0]);
			return 1;

		case GLSLstd450RoundEven:
			*rw = s_round_even(c_arg[0]);
			return 1;

		case GLSLstd450Trunc:
			*rw = s_trunc(c_arg[0]);
			return 1;

		case GLSLstd450FAbs:
			*rw = (float)fabs((double)c_arg[0]);
			return 1;

		case GLSLstd450Floor:
			*rw = floorf(c_arg[0]);
			return 1;

		case GLSLstd450Ceil:
			*rw = (float)ceil((double)c_arg[0]);
			return 1;

		case GLSLstd450Sin:
			*rw = sinf(c_arg[0]);
			return 1;

		case GLSLstd450Cos:
			*rw = cosf(c_arg[0]);
			return 1;

		case GLSLstd450Tan:
			*rw = tanf(c_arg[0]);
			return 1;

		case GLSLstd450Asin:
			*rw = (float)asin((double)c_arg[0]);
			return 1;

		case GLSLstd450Acos:
			*rw = (float)acos((double)c_arg[0]);
			return 1;

		case GLSLstd450Atan:
			*rw = (float)atan((double)c_arg[0]);
			return 1;

		case GLSLstd450Sinh:
			*rw = (float)sinh((double)c_arg[0]);
			return 1;

		case GLSLstd450Cosh:
			*rw = (float)cosh((double)c_arg[0]);
			return 1;

		case GLSLstd450Tanh:
			*rw = (float)tanh((double)c_arg[0]);
			return 1;

		case GLSLstd450Asinh:
			*rw = s_asinh(c_arg[0]);
			return 1;

		case GLSLstd450Acosh:
			*rw = s_acosh(c_arg[0]);
			return 1;

		case GLSLstd450Atanh:
			*rw = s_atanh(c_arg[0]);
			return 1;

		case GLSLstd450Atan2:
			*rw = (float)atan2((double)c_arg[0], (double)c_arg[1]);
			return 1;

		case GLSLstd450Pow:
			*rw = (float)pow((double)c_arg[0], (double)c_arg[1]);
			return 1;

		case GLSLstd450Exp:
			*rw = (float)exp((double)c_arg[0]);
			return 1;

		case GLSLstd450Log:
			*rw = (float)log((double)c_arg[0]);
			return 1;

		case GLSLstd450Exp2:
			*rw = (float)pow(2, (double)c_arg[0]);
			return 1;

		case GLSLstd450Log2:
			*rw = (float)(log((double)c_arg[0]) / log(2));
			return 1;

		case GLSLstd450Sqrt:
			*rw = (float)sqrt((double)c_arg[0]);
			return 1;

		case GLSLstd450FMin:
			*rw = s_minnum(c_arg[0], c_arg[1]);
			return 1;

		case GLSLstd450FMax:
			*rw = s_maxnum(c_arg[0], c_arg[1]);
			return 1;

		case GLSLstd450NMin:
			*rw = s_minimum_num(c_arg[0], c_arg[1]);
			return 1;

		case GLSLstd450NMax:
			*rw = s_maximum_num(c_arg[0], c_arg[1]);
			return 1;

		case GLSLstd450Fma:
			*rw = (float)(((double)c_arg[0] * (double)c_arg[1])
					+ (double)c_arg[2]);
			return 1;

		default:
			return 0;
	}
}

/** decode one literal operand of the result type. */
static float s_literal_f32(
		const aclexpr_opbincfg_extra* const c_extra,
		const aclty_sclr_t c_sclr
		) {
#if	__ACLSPV_SCLR_BF16
	if(c_sclr == ACLSPV_ID_BF16)
		return acltrl_bf16_to_f32(
				(aclspv_wrd_t)(c_extra->m_literal.m_u64 & 0xFFFFu));
#endif

	if(c_sclr == ACLSPV_ID_F16)
		return acltrl_f16_to_f32(
				(aclspv_wrd_t)(c_extra->m_literal.m_u64 & 0xFFFFu));

	return c_extra->m_literal.m_flt;
}

#endif

/** Ldexp takes an integer exponent, and Frexp / Modf write their second value
 * through a pointer. every other operand is a float converted to the result
 * type. */
static aclspv_bool_t s_slot_float(
		const aclspv_wrd_t	c_inst,
		const aclspv_wrd_t	c_idx
		) {
	if(c_idx == 0)
		return 1;

	if(c_inst == GLSLstd450Ldexp
			|| c_inst == GLSLstd450Frexp
			|| c_inst == GLSLstd450Modf)
		return 0;

	return 1;
}

/** shared body: operand conversion, width policy, scalar literal fold, then
 * OpExtInst for the rest. */
static aclspv_bool_t s_carve_glsl_math(
		aclspv_wrd_t			c_inst,
		struct aclexpr_visit_data* const ae2f_restrict	rdwr_data,
		aclspv_wrd_t* const ae2f_restrict		rdwr_prv_idval,
		aclexpr_opbincfg_extra* const ae2f_restrict	rdwr_prv_extra,
		aclspv_wrd_t* const ae2f_restrict		rdwr_lst_scale_buf,
		aclexpr_opbincfg_extra* const ae2f_restrict	rdwr_lst_extra,
		acltrl_t* const ae2f_restrict		r_ltrl
		) {
	const h_aclspv_ctx_t	CTX = rdwr_data->m_ctx;
	const aclspv_id_t	EXPECTED = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID];
	const aclspv_wrd_t	NUM = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_NUMOPRND];
	aclspv_id_t		OPS[3];
	aclspv_id_t		TY;
	aclspv_id_t		SET_ID;
	aclspv_id_t		ID;
	aclty_sclr_t		SCLR;
	aclspv_wrd_t		WIDTH;
	aclspv_wrd_t		I;

	if(NUM < 1 || NUM > 3)
		return ACLEXPR_CARVE_NO;

	TY = EXPECTED;

	if(!TY) {
		TY = rdwr_lst_extra[0].m_type_original;
		ae2f_ifezerr(TY) return ACLEXPR_CARVE_NO;
	}

	SCLR = aclty_get_simd_sclr(TY, CTX);

	if(!SCLR || !aclty_is_sclr_flt(SCLR)) {
		_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED_CARVE);
		return ACLEXPR_CARVE_NO;
	}

	/** GLSL.std.450 math supports 16/32-bit floats; f64 is deferred. */
	WIDTH = (aclspv_wrd_t)aclty_get_sclr_width(SCLR);

	if(WIDTH != 16 && WIDTH != 32) {
		_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED_CARVE);
		return ACLEXPR_CARVE_NO;
	}

	for(I = 0; I < NUM; ++I)
		OPS[I] = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + I];

	for(I = 0; I < NUM; ++I) {
		if(!s_slot_float(c_inst, I))
			continue;

		if(aclexpr_carve_cast_to_ty(
					TY
					, &OPS[I]
					, &rdwr_lst_extra[I]
					, CTX)) {
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED_CARVE);
			return ACLEXPR_CARVE_NO;
		}
	}

#if	__ACLSPV_MATH_LITERAL
	/** scalar f32/f16 literal: fold on the host. OpExtInst is not a legal
	 * OpSpecConstantOp, so a constant context needs a plain OpConstant.
	 * vectors and the pointer / exponent instructions have no folding. */
	if(aclty_get_veccfg(TY, CTX).m_num == 1) {
		aclspv_bool_t	ALL_LITERAL = 1;
		float		ARGS[3] = {0, 0, 0};
		float		FOLDED_VALUE;

		for(I = 0; I < NUM; ++I) {
			if(!s_slot_float(c_inst, I)
					|| !(rdwr_lst_extra[I].m_mask_literal
						& (aclspv_wrd_t)ACLTRL_LTRL)) {
				ALL_LITERAL = 0;
				break;
			}

			ARGS[I] = s_literal_f32(&rdwr_lst_extra[I], SCLR);
		}

		if(ALL_LITERAL && s_fold(c_inst, ARGS, &FOLDED_VALUE)) {
			acltrl_t	R;
			aclspv_id_t	FOLDED;

			R.m_u64 = 0;

			if(WIDTH == 16) {
#if	__ACLSPV_SCLR_BF16
				if(SCLR == ACLSPV_ID_BF16) {
					R.m_u64 = (aclspv_wrd2_t)
						acltrl_f32_to_bf16(FOLDED_VALUE);
					FOLDED = aclval_cfg_bf16_bits(
							(aclspv_wrd_t)(R.m_u64 & 0xFFFFu)
							, CTX);
				} else
#endif
				{
					R.m_u64 = (aclspv_wrd2_t)
						acltrl_f32_to_f16(FOLDED_VALUE);
					FOLDED = aclval_cfg_f16_bits(
							(aclspv_wrd_t)(R.m_u64 & 0xFFFFu)
							, CTX);
				}
			} else {
				R.m_flt = FOLDED_VALUE;
				FOLDED = aclval_cfg_f32(R.m_flt, CTX);
			}

			ae2f_ifezerr(FOLDED)
				return ACLEXPR_CARVE_NO;

			*r_ltrl = R;
			rdwr_prv_extra->m_literal = R;
			rdwr_prv_extra->m_type_original = TY;
			rdwr_prv_extra->m_mask_literal = ACLTRL_MASK_LTRL;
			*rdwr_prv_idval = FOLDED;

			return ACLEXPR_CARVE_OK;
		}
	}
#endif

#if	__ACLSPV_SCLR_BF16
	/** SPV_KHR_bfloat16 only allows constants, memory, function, conversion,
	 * composite and a few other instructions on bf16. there is no
	 * GLSL.std.450 arithmetic for it. literal operands were folded above;
	 * a runtime bf16 operand cannot be lowered. */
	if(SCLR == ACLSPV_ID_BF16) {
		_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED_CARVE);
		return ACLEXPR_CARVE_NO;
	}
#endif

	SET_ID = aclutil_glsl_extinst(CTX);
	ae2f_ifezerr(SET_ID) return ACLEXPR_CARVE_NO;

	ID = aclcur_cfg_extinst(
			0
			, TY
			, SET_ID
			, c_inst
			, OPS
			, NUM
			, CTX);
	ae2f_ifezerr(ID) return ACLEXPR_CARVE_NO;

	*rdwr_prv_idval = ID;
	rdwr_prv_extra->m_type_original = TY;
	rdwr_prv_extra->m_mask_literal = 0;
	rdwr_prv_extra->m_literal.m_api_uintmax = 0;
	*r_ltrl = rdwr_prv_extra->m_literal;

	return ACLEXPR_CARVE_OK;
}

aclspv_bool_t aclexpr_carve_opn_glsl_math(
		struct aclexpr_visit_data	ae2fcc_arg_sarr_restrict(rdwr_data, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_prv_idval, 1),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_prv_extra, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + 3),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_lst_extra, 3),
		acltrl_t			ae2fcc_arg_sarr_restrict(r_ltrl, 1)
		) {
	return s_carve_glsl_math(
			rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESID]
			, rdwr_data
			, rdwr_prv_idval
			, rdwr_prv_extra
			, rdwr_lst_scale_buf
			, rdwr_lst_extra
			, r_ltrl);
}
