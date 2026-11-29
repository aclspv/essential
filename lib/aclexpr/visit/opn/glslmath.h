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

#ifndef	aclexpr_visit_opn_glslmath_h
#define	aclexpr_visit_opn_glslmath_h

#include <aclexpr.h>
#include <aclexpr/visit/api.h>
#include <aclspv.h>

/** handles the GLSL.std.450 float math builtins that clang exposes with a
 * matching f32/f16 spelling:
 *
 *   __builtin_{round,roundeven,trunc,fabs,floor,ceil}f / *f16
 *   __builtin_{sin,cos,tan,asin,acos,atan,sinh,cosh,tanh}f / *f16
 *   __builtin_{asinh,acosh,atanh}f
 *   __builtin_{exp,log,exp2,log2,sqrt,pow,atan2,fmin,fmax}f / *f16
 *   __builtin_{fminimum_num,fmaximum_num}f / *f16
 *   __builtin_{fma,ldexp,frexp}f / *f16; __builtin_modff
 *   __builtin_scalbnf
 *   __builtin_elementwise_* for the same unary/binary/ternary operations
 *
 * the call's own signature fixes the expected operand type (`*f` is f32,
 * `*f16` is f16). the generic elementwise spelling leaves the type 0 and
 * keeps the operand's scalar type. the expected type rides the scale's
 * RESTYID slot; the carve does the conversion.
 * */
aclexpr_visit_lbl_t aclexpr_visit_opn_glsl_math(
		CXCursor				c_cur,
		struct aclexpr_visit_data* ae2f_restrict	rdwr_data,
		aclexpr_visit_lbl_t			c_lbl_success,
		aclexpr_visit_lbl_t			c_lbl_fail,
		aclexpr_visit_lbl_t			c_lbl_pass
		);

#endif
