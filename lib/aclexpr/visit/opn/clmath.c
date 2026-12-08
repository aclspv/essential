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

#include "./clmath.h"
#include "../../mathfold.h"

#include <aclctx/extinst.h>

#include <spirv/unified1/OpenCL.std.h>
#include <spirv/unified1/spirv.h>

#define	MATH_1(name, inst, op, ty)	{ name, inst, op, ty, 1 }
#define	MATH_2(name, inst, op, ty)	{ name, inst, op, ty, 2 }
#define	MATH_3(name, inst, op, ty)	{ name, inst, op, ty, 3 }
#define	MATH_2I(name, inst, op, ty)	MATH_2(name, inst, op, ty)
#define	MATH_2I_PTR(name, inst, op, ty)	MATH_2(name, inst, op, ty)
#define	MATH_2F_PTR(name, inst, op, ty)	MATH_2(name, inst, op, ty)

static const struct aclexpr_math_entry S_MATH_CL[] = {

	MATH_1("__builtin_acosf", OpenCLstd_Acos, ACLEXPR_MATH_ACOS, ACLSPV_ID_F32),
	MATH_1("__builtin_acoshf", OpenCLstd_Acosh, ACLEXPR_MATH_ACOSH, ACLSPV_ID_F32),
	MATH_1("__builtin_asinf", OpenCLstd_Asin, ACLEXPR_MATH_ASIN, ACLSPV_ID_F32),
	MATH_1("__builtin_asinhf", OpenCLstd_Asinh, ACLEXPR_MATH_ASINH, ACLSPV_ID_F32),
	MATH_2("__builtin_atan2f", OpenCLstd_Atan2, ACLEXPR_MATH_ATAN2, ACLSPV_ID_F32),
	MATH_1("__builtin_atanf", OpenCLstd_Atan, ACLEXPR_MATH_ATAN, ACLSPV_ID_F32),
	MATH_1("__builtin_atanhf", OpenCLstd_Atanh, ACLEXPR_MATH_ATANH, ACLSPV_ID_F32),
	MATH_1("__builtin_ceilf", OpenCLstd_Ceil, ACLEXPR_MATH_CEIL, ACLSPV_ID_F32),
	MATH_1("__builtin_cosf", OpenCLstd_Cos, ACLEXPR_MATH_COS, ACLSPV_ID_F32),
	MATH_1("__builtin_coshf", OpenCLstd_Cosh, ACLEXPR_MATH_COSH, ACLSPV_ID_F32),
	MATH_1("__builtin_exp2f", OpenCLstd_Exp2, ACLEXPR_MATH_EXP2, ACLSPV_ID_F32),
	MATH_1("__builtin_expf", OpenCLstd_Exp, ACLEXPR_MATH_EXP, ACLSPV_ID_F32),
	MATH_1("__builtin_fabsf", OpenCLstd_Fabs, ACLEXPR_MATH_FABS, ACLSPV_ID_F32),
	MATH_3("__builtin_fmaf", OpenCLstd_Fma, ACLEXPR_MATH_FMA, ACLSPV_ID_F32),
	MATH_2("__builtin_fmaxf", OpenCLstd_Fmax, ACLEXPR_MATH_FMAX, ACLSPV_ID_F32),
	MATH_2("__builtin_fmaximum_numf", OpenCLstd_Fmax, ACLEXPR_MATH_NMAX, ACLSPV_ID_F32),
	MATH_2("__builtin_fminf", OpenCLstd_Fmin, ACLEXPR_MATH_FMIN, ACLSPV_ID_F32),
	MATH_2("__builtin_fminimum_numf", OpenCLstd_Fmin, ACLEXPR_MATH_NMIN, ACLSPV_ID_F32),
	MATH_1("__builtin_floorf", OpenCLstd_Floor, ACLEXPR_MATH_FLOOR, ACLSPV_ID_F32),
	MATH_2I_PTR("__builtin_frexpf", OpenCLstd_Frexp, ACLEXPR_MATH_FREXP, ACLSPV_ID_F32),
	MATH_2I("__builtin_ldexpf", OpenCLstd_Ldexp, ACLEXPR_MATH_LDEXP, ACLSPV_ID_F32),
	MATH_1("__builtin_log2f", OpenCLstd_Log2, ACLEXPR_MATH_LOG2, ACLSPV_ID_F32),
	MATH_1("__builtin_logf", OpenCLstd_Log, ACLEXPR_MATH_LOG, ACLSPV_ID_F32),
	MATH_2F_PTR("__builtin_modff", OpenCLstd_Modf, ACLEXPR_MATH_MODF, ACLSPV_ID_F32),
	MATH_2("__builtin_powf", OpenCLstd_Pow, ACLEXPR_MATH_POW, ACLSPV_ID_F32),
	MATH_1("__builtin_roundevenf", OpenCLstd_Rint, ACLEXPR_MATH_ROUNDEVEN, ACLSPV_ID_F32),
	MATH_1("__builtin_roundf", OpenCLstd_Round, ACLEXPR_MATH_ROUND, ACLSPV_ID_F32),
	MATH_2I("__builtin_scalbnf", OpenCLstd_Ldexp, ACLEXPR_MATH_LDEXP, ACLSPV_ID_F32),
	MATH_1("__builtin_sinf", OpenCLstd_Sin, ACLEXPR_MATH_SIN, ACLSPV_ID_F32),
	MATH_1("__builtin_sinhf", OpenCLstd_Sinh, ACLEXPR_MATH_SINH, ACLSPV_ID_F32),
	MATH_1("__builtin_sqrtf", OpenCLstd_Sqrt, ACLEXPR_MATH_SQRT, ACLSPV_ID_F32),
	MATH_1("__builtin_tanf", OpenCLstd_Tan, ACLEXPR_MATH_TAN, ACLSPV_ID_F32),
	MATH_1("__builtin_tanhf", OpenCLstd_Tanh, ACLEXPR_MATH_TANH, ACLSPV_ID_F32),
	MATH_1("__builtin_truncf", OpenCLstd_Trunc, ACLEXPR_MATH_TRUNC, ACLSPV_ID_F32),

#if	__ACLSPV_SCLR_F16
	MATH_1("__builtin_acosf16", OpenCLstd_Acos, ACLEXPR_MATH_ACOS, ACLSPV_ID_F16),
	MATH_1("__builtin_asinf16", OpenCLstd_Asin, ACLEXPR_MATH_ASIN, ACLSPV_ID_F16),
	MATH_2("__builtin_atan2f16", OpenCLstd_Atan2, ACLEXPR_MATH_ATAN2, ACLSPV_ID_F16),
	MATH_1("__builtin_atanf16", OpenCLstd_Atan, ACLEXPR_MATH_ATAN, ACLSPV_ID_F16),
	MATH_1("__builtin_ceilf16", OpenCLstd_Ceil, ACLEXPR_MATH_CEIL, ACLSPV_ID_F16),
	MATH_1("__builtin_cosf16", OpenCLstd_Cos, ACLEXPR_MATH_COS, ACLSPV_ID_F16),
	MATH_1("__builtin_coshf16", OpenCLstd_Cosh, ACLEXPR_MATH_COSH, ACLSPV_ID_F16),
	MATH_1("__builtin_exp2f16", OpenCLstd_Exp2, ACLEXPR_MATH_EXP2, ACLSPV_ID_F16),
	MATH_1("__builtin_expf16", OpenCLstd_Exp, ACLEXPR_MATH_EXP, ACLSPV_ID_F16),
	MATH_1("__builtin_fabsf16", OpenCLstd_Fabs, ACLEXPR_MATH_FABS, ACLSPV_ID_F16),
	MATH_3("__builtin_fmaf16", OpenCLstd_Fma, ACLEXPR_MATH_FMA, ACLSPV_ID_F16),
	MATH_2("__builtin_fmaxf16", OpenCLstd_Fmax, ACLEXPR_MATH_FMAX, ACLSPV_ID_F16),
	MATH_2("__builtin_fmaximum_numf16", OpenCLstd_Fmax, ACLEXPR_MATH_NMAX, ACLSPV_ID_F16),
	MATH_2("__builtin_fminf16", OpenCLstd_Fmin, ACLEXPR_MATH_FMIN, ACLSPV_ID_F16),
	MATH_2("__builtin_fminimum_numf16", OpenCLstd_Fmin, ACLEXPR_MATH_NMIN, ACLSPV_ID_F16),
	MATH_1("__builtin_floorf16", OpenCLstd_Floor, ACLEXPR_MATH_FLOOR, ACLSPV_ID_F16),
	MATH_2I_PTR("__builtin_frexpf16", OpenCLstd_Frexp, ACLEXPR_MATH_FREXP, ACLSPV_ID_F16),
	MATH_2I("__builtin_ldexpf16", OpenCLstd_Ldexp, ACLEXPR_MATH_LDEXP, ACLSPV_ID_F16),
	MATH_1("__builtin_log2f16", OpenCLstd_Log2, ACLEXPR_MATH_LOG2, ACLSPV_ID_F16),
	MATH_1("__builtin_logf16", OpenCLstd_Log, ACLEXPR_MATH_LOG, ACLSPV_ID_F16),
	MATH_2("__builtin_powf16", OpenCLstd_Pow, ACLEXPR_MATH_POW, ACLSPV_ID_F16),
	MATH_1("__builtin_roundevenf16", OpenCLstd_Rint, ACLEXPR_MATH_ROUNDEVEN, ACLSPV_ID_F16),
	MATH_1("__builtin_roundf16", OpenCLstd_Round, ACLEXPR_MATH_ROUND, ACLSPV_ID_F16),
	MATH_1("__builtin_sinf16", OpenCLstd_Sin, ACLEXPR_MATH_SIN, ACLSPV_ID_F16),
	MATH_1("__builtin_sinhf16", OpenCLstd_Sinh, ACLEXPR_MATH_SINH, ACLSPV_ID_F16),
	MATH_1("__builtin_sqrtf16", OpenCLstd_Sqrt, ACLEXPR_MATH_SQRT, ACLSPV_ID_F16),
	MATH_1("__builtin_tanf16", OpenCLstd_Tan, ACLEXPR_MATH_TAN, ACLSPV_ID_F16),
	MATH_1("__builtin_tanhf16", OpenCLstd_Tanh, ACLEXPR_MATH_TANH, ACLSPV_ID_F16),
	MATH_1("__builtin_truncf16", OpenCLstd_Trunc, ACLEXPR_MATH_TRUNC, ACLSPV_ID_F16),
#endif

	MATH_1("__builtin_elementwise_abs", OpenCLstd_Fabs, ACLEXPR_MATH_FABS, 0),
	MATH_1("__builtin_elementwise_acos", OpenCLstd_Acos, ACLEXPR_MATH_ACOS, 0),
	MATH_1("__builtin_elementwise_asin", OpenCLstd_Asin, ACLEXPR_MATH_ASIN, 0),
	MATH_1("__builtin_elementwise_atan", OpenCLstd_Atan, ACLEXPR_MATH_ATAN, 0),
	MATH_2("__builtin_elementwise_atan2", OpenCLstd_Atan2, ACLEXPR_MATH_ATAN2, 0),
	MATH_1("__builtin_elementwise_ceil", OpenCLstd_Ceil, ACLEXPR_MATH_CEIL, 0),
	MATH_1("__builtin_elementwise_cos", OpenCLstd_Cos, ACLEXPR_MATH_COS, 0),
	MATH_1("__builtin_elementwise_cosh", OpenCLstd_Cosh, ACLEXPR_MATH_COSH, 0),
	MATH_1("__builtin_elementwise_exp", OpenCLstd_Exp, ACLEXPR_MATH_EXP, 0),
	MATH_1("__builtin_elementwise_exp2", OpenCLstd_Exp2, ACLEXPR_MATH_EXP2, 0),
	MATH_1("__builtin_elementwise_floor", OpenCLstd_Floor, ACLEXPR_MATH_FLOOR, 0),
	MATH_3("__builtin_elementwise_fma", OpenCLstd_Fma, ACLEXPR_MATH_FMA, 0),
	MATH_2I("__builtin_elementwise_ldexp", OpenCLstd_Ldexp, ACLEXPR_MATH_LDEXP, 0),
	MATH_1("__builtin_elementwise_log", OpenCLstd_Log, ACLEXPR_MATH_LOG, 0),
	MATH_1("__builtin_elementwise_log2", OpenCLstd_Log2, ACLEXPR_MATH_LOG2, 0),
	MATH_2("__builtin_elementwise_max", OpenCLstd_Fmax, ACLEXPR_MATH_FMAX, 0),
	MATH_2("__builtin_elementwise_maximumnum", OpenCLstd_Fmax, ACLEXPR_MATH_NMAX, 0),
	MATH_2("__builtin_elementwise_maxnum", OpenCLstd_Fmax, ACLEXPR_MATH_FMAX, 0),
	MATH_2("__builtin_elementwise_min", OpenCLstd_Fmin, ACLEXPR_MATH_FMIN, 0),
	MATH_2("__builtin_elementwise_minimumnum", OpenCLstd_Fmin, ACLEXPR_MATH_NMIN, 0),
	MATH_2("__builtin_elementwise_minnum", OpenCLstd_Fmin, ACLEXPR_MATH_FMIN, 0),
	MATH_2("__builtin_elementwise_pow", OpenCLstd_Pow, ACLEXPR_MATH_POW, 0),
	MATH_1("__builtin_elementwise_round", OpenCLstd_Round, ACLEXPR_MATH_ROUND, 0),
	MATH_1("__builtin_elementwise_roundeven", OpenCLstd_Rint, ACLEXPR_MATH_ROUNDEVEN, 0),
	MATH_1("__builtin_elementwise_sin", OpenCLstd_Sin, ACLEXPR_MATH_SIN, 0),
	MATH_1("__builtin_elementwise_sinh", OpenCLstd_Sinh, ACLEXPR_MATH_SINH, 0),
	MATH_1("__builtin_elementwise_sqrt", OpenCLstd_Sqrt, ACLEXPR_MATH_SQRT, 0),
	MATH_1("__builtin_elementwise_tan", OpenCLstd_Tan, ACLEXPR_MATH_TAN, 0),
	MATH_1("__builtin_elementwise_tanh", OpenCLstd_Tanh, ACLEXPR_MATH_TANH, 0),
	MATH_1("__builtin_elementwise_trunc", OpenCLstd_Trunc, ACLEXPR_MATH_TRUNC, 0),

	/** the clang SPIR-V builtins. smoothstep maps to OpenCL.std Smoothstep
	 * here; fwidth is a core OpFwidth (the carve emits the plain
	 * instruction), shared for its operand cast and width policy. */
	MATH_3("__builtin_spirv_smoothstep", OpenCLstd_Smoothstep, ACLEXPR_MATH_SMOOTHSTEP, 0),
	MATH_1("__builtin_spirv_fwidth", SpvOpFwidth, ACLEXPR_MATH_FWIDTH, 0),
};

#undef	MATH_1
#undef	MATH_2
#undef	MATH_3
#undef	MATH_2I
#undef	MATH_2I_PTR
#undef	MATH_2F_PTR

aclexpr_visit_lbl_t aclexpr_visit_opn_cl_math(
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
			, S_MATH_CL
			, sizeof(S_MATH_CL) / sizeof(S_MATH_CL[0])
			, ACLEXPR_OPN_CL_MATH);
}
