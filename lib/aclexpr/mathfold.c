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

#include "./mathfold.h"

#include <aclctx/err.h>
#include <aclctx/capability.h>

#include <aclcur/opX.h>
#include <aclcur/op.h>
#include <spirv/unified1/spirv.h>
#include <aclctx/extinst.h>
#include <acltrl/f16.h>
#include <acltrl/bf16.h>

#include <aclty.h>
#include <aclval.h>

#include <aclexpr/carve/util.h>

#include <aclmem.h>
#include <aclutil/scale.h>
#include <aclutil/builtin.h>
#include <util/visitfromroot.h>
#include <util/log.h>

#include <string.h>

#if	__ACLSPV_MATH_LITERAL
#	include <math.h>

#if	ae2f_stdc_v < 199900L
#define	sinf(x)		((float)sin((double)(x)))
#define	cosf(x)		((float)cos((double)(x)))
#define	tanf(x)		((float)tan((double)(x)))
#define	floorf(x)	((float)floor((double)(x)))
#endif

/** a float value split into its host bits. only used to inspect NaN and
 * signed zero without comparing floats for equality. */
union s_mathfold_bits {
	float		m_f;
	aclspv_wrd_t	m_u;
};

static aclspv_bool_t s_is_nan(const float c_x) {
	union s_mathfold_bits U;

	U.m_f = c_x;
	return (aclspv_bool_t)((U.m_u & 0x7F800000u) == 0x7F800000u
			&& (U.m_u & 0x007FFFFFu) != 0);
}

static aclspv_bool_t s_is_zero(const float c_x) {
	union s_mathfold_bits U;

	U.m_f = c_x;
	return (aclspv_bool_t)((U.m_u & 0x7FFFFFFFu) == 0);
}

static aclspv_bool_t s_is_neg_zero(const float c_x) {
	union s_mathfold_bits U;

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

/** smoothstep: 0 below `edge0`, 1 above `edge1`, a Hermite span between.
 * an undefined (zero-width) span collapses to the step. */
static float s_smoothstep(const float c_e0, const float c_e1, const float c_x) {
	union s_mathfold_bits A, B;

	A.m_f = c_e0;
	B.m_f = c_e1;

	/** a zero-width span is undefined; treat it as a plain step. compared on
	 * the bits, not with `==`, for the same reason the NaN tests above are. */
	if(A.m_u == B.m_u)
		return c_x < c_e0 ? 0.0f : 1.0f;

	{
		float T = (c_x - c_e0) / (c_e1 - c_e0);

		if(T < 0.0f)
			T = 0.0f;
		else if(T > 1.0f)
			T = 1.0f;

		return T * T * (3.0f - 2.0f * T);
	}
}
#endif

aclspv_bool_t aclexpr_math_fold(
		const enum ACLEXPR_MATH_	c_op,
		const float*			c_arg,
		float* ae2f_restrict		rw
		) {
#if	__ACLSPV_MATH_LITERAL
	switch(c_op) {
		case ACLEXPR_MATH_ROUND:
			*rw = s_round_away(c_arg[0]);
			return 1;

		case ACLEXPR_MATH_ROUNDEVEN:
			*rw = s_round_even(c_arg[0]);
			return 1;

		case ACLEXPR_MATH_TRUNC:
			*rw = s_trunc(c_arg[0]);
			return 1;

		case ACLEXPR_MATH_FABS:
			*rw = (float)fabs((double)c_arg[0]);
			return 1;

		case ACLEXPR_MATH_FLOOR:
			*rw = floorf(c_arg[0]);
			return 1;

		case ACLEXPR_MATH_CEIL:
			*rw = (float)ceil((double)c_arg[0]);
			return 1;

		case ACLEXPR_MATH_SIN:
			*rw = sinf(c_arg[0]);
			return 1;

		case ACLEXPR_MATH_COS:
			*rw = cosf(c_arg[0]);
			return 1;

		case ACLEXPR_MATH_TAN:
			*rw = tanf(c_arg[0]);
			return 1;

		case ACLEXPR_MATH_ASIN:
			*rw = (float)asin((double)c_arg[0]);
			return 1;

		case ACLEXPR_MATH_ACOS:
			*rw = (float)acos((double)c_arg[0]);
			return 1;

		case ACLEXPR_MATH_ATAN:
			*rw = (float)atan((double)c_arg[0]);
			return 1;

		case ACLEXPR_MATH_SINH:
			*rw = (float)sinh((double)c_arg[0]);
			return 1;

		case ACLEXPR_MATH_COSH:
			*rw = (float)cosh((double)c_arg[0]);
			return 1;

		case ACLEXPR_MATH_TANH:
			*rw = (float)tanh((double)c_arg[0]);
			return 1;

		case ACLEXPR_MATH_ASINH:
			*rw = s_asinh(c_arg[0]);
			return 1;

		case ACLEXPR_MATH_ACOSH:
			*rw = s_acosh(c_arg[0]);
			return 1;

		case ACLEXPR_MATH_ATANH:
			*rw = s_atanh(c_arg[0]);
			return 1;

		case ACLEXPR_MATH_ATAN2:
			*rw = (float)atan2((double)c_arg[0], (double)c_arg[1]);
			return 1;

		case ACLEXPR_MATH_SMOOTHSTEP:
			*rw = s_smoothstep(c_arg[0], c_arg[1], c_arg[2]);
			return 1;

		case ACLEXPR_MATH_POW:
			*rw = (float)pow((double)c_arg[0], (double)c_arg[1]);
			return 1;

		case ACLEXPR_MATH_EXP:
			*rw = (float)exp((double)c_arg[0]);
			return 1;

		case ACLEXPR_MATH_LOG:
			*rw = (float)log((double)c_arg[0]);
			return 1;

		case ACLEXPR_MATH_EXP2:
			*rw = (float)pow(2, (double)c_arg[0]);
			return 1;

		case ACLEXPR_MATH_LOG2:
			*rw = (float)(log((double)c_arg[0]) / log(2));
			return 1;

		case ACLEXPR_MATH_SQRT:
			*rw = (float)sqrt((double)c_arg[0]);
			return 1;

		case ACLEXPR_MATH_FMIN:
			*rw = s_minnum(c_arg[0], c_arg[1]);
			return 1;

		case ACLEXPR_MATH_FMAX:
			*rw = s_maxnum(c_arg[0], c_arg[1]);
			return 1;

		case ACLEXPR_MATH_NMIN:
			*rw = s_minimum_num(c_arg[0], c_arg[1]);
			return 1;

		case ACLEXPR_MATH_NMAX:
			*rw = s_maximum_num(c_arg[0], c_arg[1]);
			return 1;

		case ACLEXPR_MATH_FMA:
			*rw = (float)(((double)c_arg[0] * (double)c_arg[1])
					+ (double)c_arg[2]);
			return 1;

		/** these carry an integer exponent or a pointer output and have
		 * no scalar fold. the screen-space derivatives are runtime
		 * quantities: there is no host value for them either. */
		case ACLEXPR_MATH_FREXP:
		case ACLEXPR_MATH_LDEXP:
		case ACLEXPR_MATH_MODF:
		case ACLEXPR_MATH_FWIDTH:
		case ACLEXPR_MATH_DPDX:
		case ACLEXPR_MATH_DPDY:
		case ACLEXPR_MATH_DPDX_FINE:
		case ACLEXPR_MATH_DPDY_FINE:
		case ACLEXPR_MATH_FWIDTH_FINE:
		case ACLEXPR_MATH_DPDX_COARSE:
		case ACLEXPR_MATH_DPDY_COARSE:
		case ACLEXPR_MATH_FWIDTH_COARSE:
		default:
			return 0;
	}
#else
	(void)c_op;
	(void)c_arg;
	(void)rw;
	return 0;
#endif
}

#if	__ACLSPV_MATH_LITERAL
/** decode one literal operand of the result type. */
static float s_literal_f32(
		const aclexpr_opbincfg_extra* const c_extra,
		ae2f_unused const aclty_sclr_t c_sclr
		) {
#if	__ACLSPV_SCLR_BF16
	if(c_sclr == ACLSPV_ID_BF16)
		return acltrl_bf16_to_f32(
				(aclspv_wrd_t)(c_extra->m_literal.m_u64 & 0xFFFFu));
#endif

#if	__ACLSPV_SCLR_F16
	if(c_sclr == ACLSPV_ID_F16)
		return acltrl_f16_to_f32(
				(aclspv_wrd_t)(c_extra->m_literal.m_u64 & 0xFFFFu));
#endif

	return c_extra->m_literal.m_flt;
}
#endif

aclspv_bool_t aclexpr_math_slot_float(
		const enum ACLEXPR_MATH_	c_op,
		const aclspv_wrd_t		c_idx
		) {
	if(c_idx == 0)
		return 1;

	if(c_op == ACLEXPR_MATH_LDEXP
			|| c_op == ACLEXPR_MATH_FREXP
			|| c_op == ACLEXPR_MATH_MODF)
		return 0;

	return 1;
}

aclspv_bool_t aclexpr_math_is_deriv(const enum ACLEXPR_MATH_ c_op) {
	/** the derivatives are the TAIL of the enum: `ACLEXPR_MATH_FWIDTH`
	 * through `ACLEXPR_MATH_FWIDTH_COARSE`, in declaration order. a range
	 * test keeps this in step with the enum without listing every value
	 * twice (and without `-Wswitch-enum` demanding the rest). */
	return (aclspv_bool_t)(c_op >= ACLEXPR_MATH_FWIDTH
			&& c_op <= ACLEXPR_MATH_FWIDTH_COARSE);
}

aclexpr_visit_lbl_t aclexpr_math_visit(
		CXCursor				c_cur,
		struct aclexpr_visit_data* ae2f_restrict	rdwr_data,
		aclexpr_visit_lbl_t			c_lbl_success,
		aclexpr_visit_lbl_t			c_lbl_fail,
		aclexpr_visit_lbl_t			c_lbl_pass,
		const struct aclexpr_math_entry*	c_table,
		const size_t				c_count,
		const aclspv_wrd_t			c_opcode
		) {
	CXString		SPL;
	x_scale* ae2f_restrict	NEW_SCALE;
	aclspv_wrd_t* ae2f_restrict VEC;
	const struct aclexpr_math_entry* P = 0;
	unsigned		ARITY = 0;
	size_t			i;
	unsigned		I;
	enum CXChildVisitResult	RES;

	if(c_cur.kind != CXCursor_CallExpr)
		return c_lbl_pass;

	SPL = clang_getCursorSpelling(c_cur);

	for(i = 0; i < c_count; ++i) {
		/** exact match for clang's `__builtin_` names; a prefix match for
		 * this project's `aclspv_` names, which tolerate a suffix the user
		 * pastes on to name a shape (see aclutil_is_builtin_prefixed). */
		if(aclutil_is_builtin_prefixed(SPL.data, c_table[i].m_name)) {
			P = &c_table[i];
			break;
		}
	}

	clang_disposeString(SPL);

	unless(P)
		return c_lbl_pass;

	ARITY = P->m_arity;

	ae2f_ifnezerr_strict(clang_Cursor_getNumArguments(c_cur)
			!= (int)ARITY)
		return c_lbl_fail;

	NEW_SCALE = mk_scale_from_vec(
			&rdwr_data->m_ctx->m_body.m_bootscale
			, (aclspv_wrd_t)(aclutil_count_to_sz(ACLEXPR_OPBINCFG_END + ARITY)
				+ (sizeof(aclexpr_opbincfg_extra) * ARITY))
			);
	ae2f_ifezerr(NEW_SCALE) return c_lbl_fail;

	VEC = get_buf_from_scale2(aclspv_wrd_t, &rdwr_data->m_ctx->m_body.m_bootscale, *NEW_SCALE);
	ae2f_ifezerr(VEC) return c_lbl_fail;

	/** the builtin's signature fixes the expected operand type; 0 means
	 * generic (the operand type decides). the carve does the conversion. */
	VEC[ACLEXPR_OPBINCFG_NUMOPRND]	= ARITY;
	VEC[ACLEXPR_OPBINCFG_OPCODE]	= c_opcode;
	VEC[ACLEXPR_OPBINCFG_SPECCONSTANTOP] = (aclspv_wrd_t)P->m_op;
	VEC[ACLEXPR_OPBINCFG_RESTYID]	= P->m_expected;
	VEC[ACLEXPR_OPBINCFG_RESID]	= P->m_inst;
	aclmemzero(&VEC[ACLEXPR_OPBINCFG_END + ARITY]
			, (aclspv_wrd_t)(sizeof(aclexpr_opbincfg_extra) * ARITY));

	/** the scale is pushed by mk_scale_from_vec; the matching command
	 * counter is what OP_RECURSE would have pushed for a normal operator.
	 * without it the operand count belongs to the outer scale. */
	ae2f_ifnezerr_strict(s_aclmem_cgrow2(
				&rdwr_data->m_ctx->m_body.m_cmdcountstck
				, rdwr_data->m_num_cmdcounter + 1
				, sizeof(aclexpr_cmdcounterstckelm)
				, ACLSPV_COMPILE_ALLOC_FAILED))
		return c_lbl_fail;

	(void)++rdwr_data->m_num_cmdcounter;
	((aclexpr_cmdcounterstckelm* ae2f_restrict)
	 rdwr_data->m_ctx->m_body.m_cmdcountstck.m_p)
		[rdwr_data->m_num_cmdcounter - 1].m_count_oprnd = 0;

	for(I = 0; I < ARITY; ++I) {
		const CXCursor ARG = clang_Cursor_getArgument(c_cur, I);

		ae2f_ifnezerr_strict(clang_Cursor_isNull(ARG))
			return c_lbl_fail;

		RES = aclutil_visitfromroot(ARG, aclexpr_visit, rdwr_data);
		(void)RES;

		/** an argument traversal can report Break as a normal stop after
		 * the operand was carved; only a context error is fatal here. */
		aclctx_err_check(rdwr_data->m_ctx)
			return c_lbl_fail;
	}

	return c_lbl_success;
}

aclspv_bool_t aclexpr_math_carve(
		const enum ACLEXPR_MATH_	c_op,
		const aclspv_wrd_t		c_inst,
		const aclspv_id_t		c_set,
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
		_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
		return ACLEXPR_CARVE_NO;
	}

	/** float math supports 16/32-bit floats; f64 is deferred. */
	WIDTH = (aclspv_wrd_t)aclty_get_sclr_width(SCLR);

	if(WIDTH != 16 && WIDTH != 32) {
		_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
		return ACLEXPR_CARVE_NO;
	}

	for(I = 0; I < NUM; ++I)
		OPS[I] = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + I];

	for(I = 0; I < NUM; ++I) {
		if(!aclexpr_math_slot_float(c_op, I))
			continue;

		if(aclexpr_carve_cast_to_ty(
					TY
					, &OPS[I]
					, &rdwr_lst_extra[I]
					, CTX)) {
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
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
			if(!aclexpr_math_slot_float(c_op, I)
					|| !(rdwr_lst_extra[I].m_mask_literal
						& (aclspv_wrd_t)ACLTRL_LTRL)) {
				ALL_LITERAL = 0;
				break;
			}

			ARGS[I] = s_literal_f32(&rdwr_lst_extra[I], SCLR);
		}

		if(ALL_LITERAL && aclexpr_math_fold(c_op, ARGS, &FOLDED_VALUE)) {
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
	 * composite and a few other instructions on bf16. there is no extinst
	 * arithmetic for it. literal operands were folded above; a runtime bf16
	 * operand cannot be lowered. */
	if(SCLR == ACLSPV_ID_BF16) {
		_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
		return ACLEXPR_CARVE_NO;
	}
#endif

	/** the screen-space derivatives are CORE instructions (`OpDPdx`,
	 * `OpFwidth`, ...), not `OpExtInst`, and take no extinst set. they reach
	 * here after the same float cast and width policy as the rest of the
	 * family. */
	if(aclexpr_math_is_deriv(c_op)) {
		/** the Fine / Coarse forms require the `DerivativeControl`
		 * capability; the plain forms do not. declared here, at the use,
		 * the way the other instruction lanes do. */
		if(c_op >= ACLEXPR_MATH_DPDX_FINE) {
			ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
						CTX
						, SpvCapabilityDerivativeControl
						, rdwr_lst_extra[0].m_cursor))
				return ACLEXPR_CARVE_NO;
		}

		ID = aclcur_cfg_op1(0, (enum SpvOp_)c_inst, TY, OPS[0], CTX);
		ae2f_ifezerr(ID) return ACLEXPR_CARVE_NO;

		*rdwr_prv_idval = ID;
		rdwr_prv_extra->m_type_original = TY;
		rdwr_prv_extra->m_mask_literal = 0;
		rdwr_prv_extra->m_literal.m_api_uintmax = 0;
		*r_ltrl = rdwr_prv_extra->m_literal;

		return ACLEXPR_CARVE_OK;
	}

	ID = aclcur_cfg_extinst(
			0
			, TY
			, c_set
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
