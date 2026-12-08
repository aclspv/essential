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
#include "../../mathfold.h"

#include <aclctx/extinst.h>

#include <spirv/unified1/GLSL.std.450.h>
#include <spirv/unified1/spirv.h>

#define	MATH_1(name, inst, op, ty)	{ name, inst, op, ty, 1 }
#define	MATH_2(name, inst, op, ty)	{ name, inst, op, ty, 2 }
#define	MATH_3(name, inst, op, ty)	{ name, inst, op, ty, 3 }
#define	MATH_2I(name, inst, op, ty)	MATH_2(name, inst, op, ty)
#define	MATH_2I_PTR(name, inst, op, ty)	MATH_2(name, inst, op, ty)
#define	MATH_2F_PTR(name, inst, op, ty)	MATH_2(name, inst, op, ty)

static const struct aclexpr_math_entry S_MATH[] = {

	MATH_1("__builtin_acosf", GLSLstd450Acos, ACLEXPR_MATH_ACOS, ACLSPV_ID_F32),
	MATH_1("__builtin_acoshf", GLSLstd450Acosh, ACLEXPR_MATH_ACOSH, ACLSPV_ID_F32),
	MATH_1("__builtin_asinf", GLSLstd450Asin, ACLEXPR_MATH_ASIN, ACLSPV_ID_F32),
	MATH_1("__builtin_asinhf", GLSLstd450Asinh, ACLEXPR_MATH_ASINH, ACLSPV_ID_F32),
	MATH_2("__builtin_atan2f", GLSLstd450Atan2, ACLEXPR_MATH_ATAN2, ACLSPV_ID_F32),
	MATH_1("__builtin_atanf", GLSLstd450Atan, ACLEXPR_MATH_ATAN, ACLSPV_ID_F32),
	MATH_1("__builtin_atanhf", GLSLstd450Atanh, ACLEXPR_MATH_ATANH, ACLSPV_ID_F32),
	MATH_1("__builtin_ceilf", GLSLstd450Ceil, ACLEXPR_MATH_CEIL, ACLSPV_ID_F32),
	MATH_1("__builtin_cosf", GLSLstd450Cos, ACLEXPR_MATH_COS, ACLSPV_ID_F32),
	MATH_1("__builtin_coshf", GLSLstd450Cosh, ACLEXPR_MATH_COSH, ACLSPV_ID_F32),
	MATH_1("__builtin_exp2f", GLSLstd450Exp2, ACLEXPR_MATH_EXP2, ACLSPV_ID_F32),
	MATH_1("__builtin_expf", GLSLstd450Exp, ACLEXPR_MATH_EXP, ACLSPV_ID_F32),
	MATH_1("__builtin_fabsf", GLSLstd450FAbs, ACLEXPR_MATH_FABS, ACLSPV_ID_F32),
	MATH_3("__builtin_fmaf", GLSLstd450Fma, ACLEXPR_MATH_FMA, ACLSPV_ID_F32),
	MATH_2("__builtin_fmaxf", GLSLstd450FMax, ACLEXPR_MATH_FMAX, ACLSPV_ID_F32),
	MATH_2("__builtin_fmaximum_numf", GLSLstd450NMax, ACLEXPR_MATH_NMAX, ACLSPV_ID_F32),
	MATH_2("__builtin_fminf", GLSLstd450FMin, ACLEXPR_MATH_FMIN, ACLSPV_ID_F32),
	MATH_2("__builtin_fminimum_numf", GLSLstd450NMin, ACLEXPR_MATH_NMIN, ACLSPV_ID_F32),
	MATH_1("__builtin_floorf", GLSLstd450Floor, ACLEXPR_MATH_FLOOR, ACLSPV_ID_F32),
	MATH_2I_PTR("__builtin_frexpf", GLSLstd450Frexp, ACLEXPR_MATH_FREXP, ACLSPV_ID_F32),
	MATH_2I("__builtin_ldexpf", GLSLstd450Ldexp, ACLEXPR_MATH_LDEXP, ACLSPV_ID_F32),
	MATH_1("__builtin_log2f", GLSLstd450Log2, ACLEXPR_MATH_LOG2, ACLSPV_ID_F32),
	MATH_1("__builtin_logf", GLSLstd450Log, ACLEXPR_MATH_LOG, ACLSPV_ID_F32),
	MATH_2F_PTR("__builtin_modff", GLSLstd450Modf, ACLEXPR_MATH_MODF, ACLSPV_ID_F32),
	MATH_2("__builtin_powf", GLSLstd450Pow, ACLEXPR_MATH_POW, ACLSPV_ID_F32),
	MATH_1("__builtin_roundevenf", GLSLstd450RoundEven, ACLEXPR_MATH_ROUNDEVEN, ACLSPV_ID_F32),
	MATH_1("__builtin_roundf", GLSLstd450Round, ACLEXPR_MATH_ROUND, ACLSPV_ID_F32),
	MATH_2I("__builtin_scalbnf", GLSLstd450Ldexp, ACLEXPR_MATH_LDEXP, ACLSPV_ID_F32),
	MATH_1("__builtin_sinf", GLSLstd450Sin, ACLEXPR_MATH_SIN, ACLSPV_ID_F32),
	MATH_1("__builtin_sinhf", GLSLstd450Sinh, ACLEXPR_MATH_SINH, ACLSPV_ID_F32),
	MATH_1("__builtin_sqrtf", GLSLstd450Sqrt, ACLEXPR_MATH_SQRT, ACLSPV_ID_F32),
	MATH_1("__builtin_tanf", GLSLstd450Tan, ACLEXPR_MATH_TAN, ACLSPV_ID_F32),
	MATH_1("__builtin_tanhf", GLSLstd450Tanh, ACLEXPR_MATH_TANH, ACLSPV_ID_F32),
	MATH_1("__builtin_truncf", GLSLstd450Trunc, ACLEXPR_MATH_TRUNC, ACLSPV_ID_F32),

#if	__ACLSPV_SCLR_F16
	MATH_1("__builtin_acosf16", GLSLstd450Acos, ACLEXPR_MATH_ACOS, ACLSPV_ID_F16),
	MATH_1("__builtin_asinf16", GLSLstd450Asin, ACLEXPR_MATH_ASIN, ACLSPV_ID_F16),
	MATH_2("__builtin_atan2f16", GLSLstd450Atan2, ACLEXPR_MATH_ATAN2, ACLSPV_ID_F16),
	MATH_1("__builtin_atanf16", GLSLstd450Atan, ACLEXPR_MATH_ATAN, ACLSPV_ID_F16),
	MATH_1("__builtin_ceilf16", GLSLstd450Ceil, ACLEXPR_MATH_CEIL, ACLSPV_ID_F16),
	MATH_1("__builtin_cosf16", GLSLstd450Cos, ACLEXPR_MATH_COS, ACLSPV_ID_F16),
	MATH_1("__builtin_coshf16", GLSLstd450Cosh, ACLEXPR_MATH_COSH, ACLSPV_ID_F16),
	MATH_1("__builtin_exp2f16", GLSLstd450Exp2, ACLEXPR_MATH_EXP2, ACLSPV_ID_F16),
	MATH_1("__builtin_expf16", GLSLstd450Exp, ACLEXPR_MATH_EXP, ACLSPV_ID_F16),
	MATH_1("__builtin_fabsf16", GLSLstd450FAbs, ACLEXPR_MATH_FABS, ACLSPV_ID_F16),
	MATH_3("__builtin_fmaf16", GLSLstd450Fma, ACLEXPR_MATH_FMA, ACLSPV_ID_F16),
	MATH_2("__builtin_fmaxf16", GLSLstd450FMax, ACLEXPR_MATH_FMAX, ACLSPV_ID_F16),
	MATH_2("__builtin_fmaximum_numf16", GLSLstd450NMax, ACLEXPR_MATH_NMAX, ACLSPV_ID_F16),
	MATH_2("__builtin_fminf16", GLSLstd450FMin, ACLEXPR_MATH_FMIN, ACLSPV_ID_F16),
	MATH_2("__builtin_fminimum_numf16", GLSLstd450NMin, ACLEXPR_MATH_NMIN, ACLSPV_ID_F16),
	MATH_1("__builtin_floorf16", GLSLstd450Floor, ACLEXPR_MATH_FLOOR, ACLSPV_ID_F16),
	MATH_2I_PTR("__builtin_frexpf16", GLSLstd450Frexp, ACLEXPR_MATH_FREXP, ACLSPV_ID_F16),
	MATH_2I("__builtin_ldexpf16", GLSLstd450Ldexp, ACLEXPR_MATH_LDEXP, ACLSPV_ID_F16),
	MATH_1("__builtin_log2f16", GLSLstd450Log2, ACLEXPR_MATH_LOG2, ACLSPV_ID_F16),
	MATH_1("__builtin_logf16", GLSLstd450Log, ACLEXPR_MATH_LOG, ACLSPV_ID_F16),
	MATH_2("__builtin_powf16", GLSLstd450Pow, ACLEXPR_MATH_POW, ACLSPV_ID_F16),
	MATH_1("__builtin_roundevenf16", GLSLstd450RoundEven, ACLEXPR_MATH_ROUNDEVEN, ACLSPV_ID_F16),
	MATH_1("__builtin_roundf16", GLSLstd450Round, ACLEXPR_MATH_ROUND, ACLSPV_ID_F16),
	MATH_1("__builtin_sinf16", GLSLstd450Sin, ACLEXPR_MATH_SIN, ACLSPV_ID_F16),
	MATH_1("__builtin_sinhf16", GLSLstd450Sinh, ACLEXPR_MATH_SINH, ACLSPV_ID_F16),
	MATH_1("__builtin_sqrtf16", GLSLstd450Sqrt, ACLEXPR_MATH_SQRT, ACLSPV_ID_F16),
	MATH_1("__builtin_tanf16", GLSLstd450Tan, ACLEXPR_MATH_TAN, ACLSPV_ID_F16),
	MATH_1("__builtin_tanhf16", GLSLstd450Tanh, ACLEXPR_MATH_TANH, ACLSPV_ID_F16),
	MATH_1("__builtin_truncf16", GLSLstd450Trunc, ACLEXPR_MATH_TRUNC, ACLSPV_ID_F16),
#endif

	MATH_1("__builtin_elementwise_abs", GLSLstd450FAbs, ACLEXPR_MATH_FABS, 0),
	MATH_1("__builtin_elementwise_acos", GLSLstd450Acos, ACLEXPR_MATH_ACOS, 0),
	MATH_1("__builtin_elementwise_asin", GLSLstd450Asin, ACLEXPR_MATH_ASIN, 0),
	MATH_1("__builtin_elementwise_atan", GLSLstd450Atan, ACLEXPR_MATH_ATAN, 0),
	MATH_2("__builtin_elementwise_atan2", GLSLstd450Atan2, ACLEXPR_MATH_ATAN2, 0),
	MATH_1("__builtin_elementwise_ceil", GLSLstd450Ceil, ACLEXPR_MATH_CEIL, 0),
	MATH_1("__builtin_elementwise_cos", GLSLstd450Cos, ACLEXPR_MATH_COS, 0),
	MATH_1("__builtin_elementwise_cosh", GLSLstd450Cosh, ACLEXPR_MATH_COSH, 0),
	MATH_1("__builtin_elementwise_exp", GLSLstd450Exp, ACLEXPR_MATH_EXP, 0),
	MATH_1("__builtin_elementwise_exp2", GLSLstd450Exp2, ACLEXPR_MATH_EXP2, 0),
	MATH_1("__builtin_elementwise_floor", GLSLstd450Floor, ACLEXPR_MATH_FLOOR, 0),
	MATH_3("__builtin_elementwise_fma", GLSLstd450Fma, ACLEXPR_MATH_FMA, 0),
	MATH_2I("__builtin_elementwise_ldexp", GLSLstd450Ldexp, ACLEXPR_MATH_LDEXP, 0),
	MATH_1("__builtin_elementwise_log", GLSLstd450Log, ACLEXPR_MATH_LOG, 0),
	MATH_1("__builtin_elementwise_log2", GLSLstd450Log2, ACLEXPR_MATH_LOG2, 0),
	MATH_2("__builtin_elementwise_max", GLSLstd450FMax, ACLEXPR_MATH_FMAX, 0),
	MATH_2("__builtin_elementwise_maximumnum", GLSLstd450NMax, ACLEXPR_MATH_NMAX, 0),
	MATH_2("__builtin_elementwise_maxnum", GLSLstd450FMax, ACLEXPR_MATH_FMAX, 0),
	MATH_2("__builtin_elementwise_min", GLSLstd450FMin, ACLEXPR_MATH_FMIN, 0),
	MATH_2("__builtin_elementwise_minimumnum", GLSLstd450NMin, ACLEXPR_MATH_NMIN, 0),
	MATH_2("__builtin_elementwise_minnum", GLSLstd450FMin, ACLEXPR_MATH_FMIN, 0),
	MATH_2("__builtin_elementwise_pow", GLSLstd450Pow, ACLEXPR_MATH_POW, 0),
	MATH_1("__builtin_elementwise_round", GLSLstd450Round, ACLEXPR_MATH_ROUND, 0),
	MATH_1("__builtin_elementwise_roundeven", GLSLstd450RoundEven, ACLEXPR_MATH_ROUNDEVEN, 0),
	MATH_1("__builtin_elementwise_sin", GLSLstd450Sin, ACLEXPR_MATH_SIN, 0),
	MATH_1("__builtin_elementwise_sinh", GLSLstd450Sinh, ACLEXPR_MATH_SINH, 0),
	MATH_1("__builtin_elementwise_sqrt", GLSLstd450Sqrt, ACLEXPR_MATH_SQRT, 0),
	MATH_1("__builtin_elementwise_tan", GLSLstd450Tan, ACLEXPR_MATH_TAN, 0),
	MATH_1("__builtin_elementwise_tanh", GLSLstd450Tanh, ACLEXPR_MATH_TANH, 0),
	MATH_1("__builtin_elementwise_trunc", GLSLstd450Trunc, ACLEXPR_MATH_TRUNC, 0),

	/** the clang SPIR-V builtins. smoothstep is GLSL.std.450 SmoothStep;
	 * fwidth is a core OpFwidth, carried here only for the shared operand
	 * cast and width policy (the carve emits the plain instruction). both
	 * are generic: the operand type decides, so a vecN matches too. */
	MATH_3("__builtin_spirv_smoothstep", GLSLstd450SmoothStep, ACLEXPR_MATH_SMOOTHSTEP, 0),
	MATH_1("__builtin_spirv_fwidth", SpvOpFwidth, ACLEXPR_MATH_FWIDTH, 0),

	/** the screen-space derivative family. every one is a CORE instruction
	 * (no extinst set), so the carve emits `aclcur_cfg_op1` and imports
	 * nothing. `fwidth` has a clang spelling above; the rest are this
	 * project's `aclspv_` builtins, declared by the user for their signature
	 * (the matcher tolerates a suffix the user pastes on). all are generic:
	 * the operand type fixes the shape. a derivative needs a fragment stage.
	 *
	 * ORDER MATTERS: the `aclspv_` matcher is a PREFIX match, so a longer
	 * spelling must come before the shorter one it extends — `aclspv_ddx_fine`
	 * before `aclspv_ddx`, or the fine call would match the plain entry. */
	MATH_1("aclspv_ddx_fine", SpvOpDPdxFine, ACLEXPR_MATH_DPDX_FINE, 0),
	MATH_1("aclspv_ddy_fine", SpvOpDPdyFine, ACLEXPR_MATH_DPDY_FINE, 0),
	MATH_1("aclspv_fwidth_fine", SpvOpFwidthFine, ACLEXPR_MATH_FWIDTH_FINE, 0),
	MATH_1("aclspv_ddx_coarse", SpvOpDPdxCoarse, ACLEXPR_MATH_DPDX_COARSE, 0),
	MATH_1("aclspv_ddy_coarse", SpvOpDPdyCoarse, ACLEXPR_MATH_DPDY_COARSE, 0),
	MATH_1("aclspv_fwidth_coarse", SpvOpFwidthCoarse, ACLEXPR_MATH_FWIDTH_COARSE, 0),
	MATH_1("aclspv_ddx", SpvOpDPdx, ACLEXPR_MATH_DPDX, 0),
	MATH_1("aclspv_ddy", SpvOpDPdy, ACLEXPR_MATH_DPDY, 0),
};

#undef	MATH_1
#undef	MATH_2
#undef	MATH_3
#undef	MATH_2I
#undef	MATH_2I_PTR
#undef	MATH_2F_PTR

aclexpr_visit_lbl_t aclexpr_visit_opn_glsl_math(
		CXCursor				c_cur,
		struct aclexpr_visit_data* ae2f_restrict	rdwr_data,
		aclexpr_visit_lbl_t			c_lbl_success,
		aclexpr_visit_lbl_t			c_lbl_fail,
		aclexpr_visit_lbl_t			c_lbl_pass
		) {
	return aclexpr_math_visit(
			c_cur
			, rdwr_data
			, c_lbl_success
			, c_lbl_fail
			, c_lbl_pass
			, S_MATH
			, sizeof(S_MATH) / sizeof(S_MATH[0])
			, ACLEXPR_OPN_GLSL_MATH);
}
