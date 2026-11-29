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

#include <aclexpr.h>
#include <aclexpr/op.h>

#include <aclmem.h>
#include <aclutil/wrdemit.h>

#include <aclutil/scale.h>
#include <util/visitfromroot.h>

#include <spirv/unified1/GLSL.std.450.h>

#include <string.h>

/** one spelling -> one GLSL.std.450 instruction.
 *
 * `m_expected` is the type the builtin's signature fixes: f32 for `*f`,
 * f16 for `*f16`, and 0 for the generic `__builtin_elementwise_*` spelling
 * whose operand type decides. the carve chooses which operand is an integer
 * or pointer from the instruction itself (Ldexp, Frexp, Modf).
 * */
struct s_glslmath {
	const char*	m_name;
	aclspv_wrd_t	m_inst;
	aclspv_id_t	m_expected;
	unsigned char	m_arity;
};

#define	GLSLMATH_1(name, inst, ty)	{ name, inst, ty, 1 }
#define	GLSLMATH_2(name, inst, ty)	{ name, inst, ty, 2 }
#define	GLSLMATH_3(name, inst, ty)	{ name, inst, ty, 3 }
#define	GLSLMATH_2I(name, inst, ty)	GLSLMATH_2(name, inst, ty)
#define	GLSLMATH_2I_PTR(name, inst, ty)	GLSLMATH_2(name, inst, ty)
#define	GLSLMATH_2F_PTR(name, inst, ty)	GLSLMATH_2(name, inst, ty)

static const struct s_glslmath S_MATH[] = {
	GLSLMATH_1("__builtin_acosf",		GLSLstd450Acos,		ACLSPV_ID_F32),
	GLSLMATH_1("__builtin_acoshf",		GLSLstd450Acosh,	ACLSPV_ID_F32),
	GLSLMATH_1("__builtin_asinf",		GLSLstd450Asin,		ACLSPV_ID_F32),
	GLSLMATH_1("__builtin_asinhf",		GLSLstd450Asinh,	ACLSPV_ID_F32),
	GLSLMATH_2("__builtin_atan2f",		GLSLstd450Atan2,	ACLSPV_ID_F32),
	GLSLMATH_1("__builtin_atanf",		GLSLstd450Atan,		ACLSPV_ID_F32),
	GLSLMATH_1("__builtin_atanhf",		GLSLstd450Atanh,	ACLSPV_ID_F32),
	GLSLMATH_1("__builtin_ceilf",		GLSLstd450Ceil,		ACLSPV_ID_F32),
	GLSLMATH_1("__builtin_cosf",		GLSLstd450Cos,		ACLSPV_ID_F32),
	GLSLMATH_1("__builtin_coshf",		GLSLstd450Cosh,		ACLSPV_ID_F32),
	GLSLMATH_1("__builtin_exp2f",		GLSLstd450Exp2,		ACLSPV_ID_F32),
	GLSLMATH_1("__builtin_expf",		GLSLstd450Exp,		ACLSPV_ID_F32),
	GLSLMATH_1("__builtin_fabsf",		GLSLstd450FAbs,		ACLSPV_ID_F32),
	GLSLMATH_3("__builtin_fmaf",		GLSLstd450Fma,		ACLSPV_ID_F32),
	GLSLMATH_2("__builtin_fmaxf",		GLSLstd450FMax,		ACLSPV_ID_F32),
	GLSLMATH_2("__builtin_fmaximum_numf",	GLSLstd450NMax,		ACLSPV_ID_F32),
	GLSLMATH_2("__builtin_fminf",		GLSLstd450FMin,		ACLSPV_ID_F32),
	GLSLMATH_2("__builtin_fminimum_numf",	GLSLstd450NMin,		ACLSPV_ID_F32),
	GLSLMATH_1("__builtin_floorf",		GLSLstd450Floor,	ACLSPV_ID_F32),
	GLSLMATH_2I_PTR("__builtin_frexpf",	GLSLstd450Frexp,	ACLSPV_ID_F32),
	GLSLMATH_2I("__builtin_ldexpf",		GLSLstd450Ldexp,	ACLSPV_ID_F32),
	GLSLMATH_1("__builtin_log2f",		GLSLstd450Log2,		ACLSPV_ID_F32),
	GLSLMATH_1("__builtin_logf",		GLSLstd450Log,		ACLSPV_ID_F32),
	GLSLMATH_2F_PTR("__builtin_modff",	GLSLstd450Modf,		ACLSPV_ID_F32),
	GLSLMATH_2("__builtin_powf",		GLSLstd450Pow,		ACLSPV_ID_F32),
	GLSLMATH_1("__builtin_roundevenf",	GLSLstd450RoundEven,	ACLSPV_ID_F32),
	GLSLMATH_1("__builtin_roundf",		GLSLstd450Round,	ACLSPV_ID_F32),
	GLSLMATH_2I("__builtin_scalbnf",	GLSLstd450Ldexp,	ACLSPV_ID_F32),
	GLSLMATH_1("__builtin_sinf",		GLSLstd450Sin,		ACLSPV_ID_F32),
	GLSLMATH_1("__builtin_sinhf",		GLSLstd450Sinh,		ACLSPV_ID_F32),
	GLSLMATH_1("__builtin_sqrtf",		GLSLstd450Sqrt,		ACLSPV_ID_F32),
	GLSLMATH_1("__builtin_tanf",		GLSLstd450Tan,		ACLSPV_ID_F32),
	GLSLMATH_1("__builtin_tanhf",		GLSLstd450Tanh,		ACLSPV_ID_F32),
	GLSLMATH_1("__builtin_truncf",		GLSLstd450Trunc,	ACLSPV_ID_F32),

#if	__ACLSPV_SCLR_F16
	GLSLMATH_1("__builtin_acosf16",		GLSLstd450Acos,		ACLSPV_ID_F16),
	GLSLMATH_1("__builtin_asinf16",		GLSLstd450Asin,		ACLSPV_ID_F16),
	GLSLMATH_2("__builtin_atan2f16",	GLSLstd450Atan2,	ACLSPV_ID_F16),
	GLSLMATH_1("__builtin_atanf16",		GLSLstd450Atan,		ACLSPV_ID_F16),
	GLSLMATH_1("__builtin_ceilf16",		GLSLstd450Ceil,		ACLSPV_ID_F16),
	GLSLMATH_1("__builtin_cosf16",		GLSLstd450Cos,		ACLSPV_ID_F16),
	GLSLMATH_1("__builtin_coshf16",		GLSLstd450Cosh,		ACLSPV_ID_F16),
	GLSLMATH_1("__builtin_exp2f16",		GLSLstd450Exp2,		ACLSPV_ID_F16),
	GLSLMATH_1("__builtin_expf16",		GLSLstd450Exp,		ACLSPV_ID_F16),
	GLSLMATH_1("__builtin_fabsf16",		GLSLstd450FAbs,		ACLSPV_ID_F16),
	GLSLMATH_3("__builtin_fmaf16",		GLSLstd450Fma,		ACLSPV_ID_F16),
	GLSLMATH_2("__builtin_fmaxf16",		GLSLstd450FMax,		ACLSPV_ID_F16),
	GLSLMATH_2("__builtin_fmaximum_numf16",	GLSLstd450NMax,		ACLSPV_ID_F16),
	GLSLMATH_2("__builtin_fminf16",		GLSLstd450FMin,		ACLSPV_ID_F16),
	GLSLMATH_2("__builtin_fminimum_numf16",	GLSLstd450NMin,		ACLSPV_ID_F16),
	GLSLMATH_1("__builtin_floorf16",	GLSLstd450Floor,	ACLSPV_ID_F16),
	GLSLMATH_2I_PTR("__builtin_frexpf16",	GLSLstd450Frexp,	ACLSPV_ID_F16),
	GLSLMATH_2I("__builtin_ldexpf16",	GLSLstd450Ldexp,	ACLSPV_ID_F16),
	GLSLMATH_1("__builtin_log2f16",		GLSLstd450Log2,		ACLSPV_ID_F16),
	GLSLMATH_1("__builtin_logf16",		GLSLstd450Log,		ACLSPV_ID_F16),
	GLSLMATH_2("__builtin_powf16",		GLSLstd450Pow,		ACLSPV_ID_F16),
	GLSLMATH_1("__builtin_roundevenf16",	GLSLstd450RoundEven,	ACLSPV_ID_F16),
	GLSLMATH_1("__builtin_roundf16",	GLSLstd450Round,	ACLSPV_ID_F16),
	GLSLMATH_1("__builtin_sinf16",		GLSLstd450Sin,		ACLSPV_ID_F16),
	GLSLMATH_1("__builtin_sinhf16",		GLSLstd450Sinh,		ACLSPV_ID_F16),
	GLSLMATH_1("__builtin_sqrtf16",		GLSLstd450Sqrt,		ACLSPV_ID_F16),
	GLSLMATH_1("__builtin_tanf16",		GLSLstd450Tan,		ACLSPV_ID_F16),
	GLSLMATH_1("__builtin_tanhf16",		GLSLstd450Tanh,		ACLSPV_ID_F16),
	GLSLMATH_1("__builtin_truncf16",	GLSLstd450Trunc,	ACLSPV_ID_F16),
#endif

	GLSLMATH_1("__builtin_elementwise_abs",		GLSLstd450FAbs,		0),
	GLSLMATH_1("__builtin_elementwise_acos",	GLSLstd450Acos,		0),
	GLSLMATH_1("__builtin_elementwise_asin",	GLSLstd450Asin,		0),
	GLSLMATH_1("__builtin_elementwise_atan",	GLSLstd450Atan,		0),
	GLSLMATH_2("__builtin_elementwise_atan2",	GLSLstd450Atan2,	0),
	GLSLMATH_1("__builtin_elementwise_ceil",	GLSLstd450Ceil,		0),
	GLSLMATH_1("__builtin_elementwise_cos",		GLSLstd450Cos,		0),
	GLSLMATH_1("__builtin_elementwise_cosh",	GLSLstd450Cosh,		0),
	GLSLMATH_1("__builtin_elementwise_exp",		GLSLstd450Exp,		0),
	GLSLMATH_1("__builtin_elementwise_exp2",	GLSLstd450Exp2,		0),
	GLSLMATH_1("__builtin_elementwise_floor",	GLSLstd450Floor,	0),
	GLSLMATH_3("__builtin_elementwise_fma",		GLSLstd450Fma,		0),
	GLSLMATH_2I("__builtin_elementwise_ldexp",	GLSLstd450Ldexp,	0),
	GLSLMATH_1("__builtin_elementwise_log",		GLSLstd450Log,		0),
	GLSLMATH_1("__builtin_elementwise_log2",	GLSLstd450Log2,		0),
	GLSLMATH_2("__builtin_elementwise_max",		GLSLstd450FMax,		0),
	GLSLMATH_2("__builtin_elementwise_maximumnum",	GLSLstd450NMax,		0),
	GLSLMATH_2("__builtin_elementwise_maxnum",	GLSLstd450FMax,		0),
	GLSLMATH_2("__builtin_elementwise_min",		GLSLstd450FMin,		0),
	GLSLMATH_2("__builtin_elementwise_minimumnum",	GLSLstd450NMin,		0),
	GLSLMATH_2("__builtin_elementwise_minnum",	GLSLstd450FMin,		0),
	GLSLMATH_2("__builtin_elementwise_pow",		GLSLstd450Pow,		0),
	GLSLMATH_1("__builtin_elementwise_round",	GLSLstd450Round,	0),
	GLSLMATH_1("__builtin_elementwise_roundeven",	GLSLstd450RoundEven,	0),
	GLSLMATH_1("__builtin_elementwise_sin",		GLSLstd450Sin,		0),
	GLSLMATH_1("__builtin_elementwise_sinh",	GLSLstd450Sinh,		0),
	GLSLMATH_1("__builtin_elementwise_sqrt",	GLSLstd450Sqrt,		0),
	GLSLMATH_1("__builtin_elementwise_tan",		GLSLstd450Tan,		0),
	GLSLMATH_1("__builtin_elementwise_tanh",	GLSLstd450Tanh,		0),
	GLSLMATH_1("__builtin_elementwise_trunc",	GLSLstd450Trunc,	0),
};

#undef	GLSLMATH_1
#undef	GLSLMATH_2
#undef	GLSLMATH_3
#undef	GLSLMATH_2I
#undef	GLSLMATH_2I_PTR
#undef	GLSLMATH_2F_PTR

/** a CallExpr has the callee as its first child and the arguments after it.
 * the callee must not enter the expression operand stream, so this handler
 * pushes the math scale and visits only the argument subtrees; the last
 * argument's OP0_ then carves this scale normally.
 * */
aclexpr_visit_lbl_t aclexpr_visit_opn_glsl_math(
		CXCursor				c_cur,
		struct aclexpr_visit_data* ae2f_restrict	rdwr_data,
		aclexpr_visit_lbl_t			c_lbl_success,
		aclexpr_visit_lbl_t			c_lbl_fail,
		aclexpr_visit_lbl_t			c_lbl_pass
		) {
	CXString		SPL;
	x_scale* ae2f_restrict	NEW_SCALE;
	aclspv_wrd_t* ae2f_restrict VEC;
	aclspv_wrd_t		OP = 0;
	aclspv_id_t		EXPECTED = 0;
	unsigned		ARITY = 0;
	size_t			i;
	unsigned		I;
	enum CXChildVisitResult	RES;

	if(c_cur.kind != CXCursor_CallExpr)
		return c_lbl_pass;

	SPL = clang_getCursorSpelling(c_cur);

	for(i = 0; i < sizeof(S_MATH) / sizeof(S_MATH[0]); ++i) {
		if(!strcmp(SPL.data, S_MATH[i].m_name)) {
			OP = S_MATH[i].m_inst;
			EXPECTED = S_MATH[i].m_expected;
			ARITY = S_MATH[i].m_arity;
			break;
		}
	}

	clang_disposeString(SPL);

	unless(OP)
		return c_lbl_pass;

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
	VEC[ACLEXPR_OPBINCFG_OPCODE]	= ACLEXPR_OPN_GLSL_MATH;
	VEC[ACLEXPR_OPBINCFG_RESTYID]	= EXPECTED;
	VEC[ACLEXPR_OPBINCFG_RESID]	= OP;
	aclmemzero(&VEC[ACLEXPR_OPBINCFG_END + ARITY]
			, (aclspv_wrd_t)(sizeof(aclexpr_opbincfg_extra) * ARITY));

	/** the scale is pushed by mk_scale_from_vec; the matching command
	 * counter is what OP_RECURSE would have pushed for a normal operator.
	 * without it the operand count belongs to the outer scale. */
	ae2f_ifnezerr_strict(s_aclmem_cgrow2(
				&rdwr_data->m_ctx->m_body.m_cmdcountstck
				, rdwr_data->m_num_cmdcounter + 1
				, sizeof(aclexpr_cmdcounterstckelm)
				, ACLSPV_COMPILE_ALLOC_FAILED_EXPR))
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
