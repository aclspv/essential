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

#ifndef	aclexpr_mathfold_h
#define	aclexpr_mathfold_h

#include <aclexpr.h>
#include <aclexpr/op.h>
#include <aclexpr/visit/api.h>
#include <aclexpr/carve/api.h>

/** The operation a float-math builtin performs, independent of the extinst
 * set that spells it.  GLSL.std.450 and OpenCL.std use different instruction
 * numbers for the same operation, so the visit records this value beside the
 * raw instruction number and the shared carve uses it for folding. */
enum ACLEXPR_MATH_ {
	ACLEXPR_MATH_ACOS,
	ACLEXPR_MATH_ACOSH,
	ACLEXPR_MATH_ASIN,
	ACLEXPR_MATH_ASINH,
	ACLEXPR_MATH_ATAN,
	ACLEXPR_MATH_ATAN2,
	ACLEXPR_MATH_ATANH,
	ACLEXPR_MATH_CEIL,
	ACLEXPR_MATH_COS,
	ACLEXPR_MATH_COSH,
	ACLEXPR_MATH_EXP,
	ACLEXPR_MATH_EXP2,
	ACLEXPR_MATH_FABS,
	ACLEXPR_MATH_FLOOR,
	ACLEXPR_MATH_FMA,
	ACLEXPR_MATH_FMAX,
	ACLEXPR_MATH_FMIN,
	ACLEXPR_MATH_FREXP,
	ACLEXPR_MATH_LDEXP,
	ACLEXPR_MATH_LOG,
	ACLEXPR_MATH_LOG2,
	ACLEXPR_MATH_MODF,
	ACLEXPR_MATH_NMAX,
	ACLEXPR_MATH_NMIN,
	ACLEXPR_MATH_POW,
	ACLEXPR_MATH_ROUND,
	ACLEXPR_MATH_ROUNDEVEN,
	ACLEXPR_MATH_SIN,
	ACLEXPR_MATH_SINH,
	ACLEXPR_MATH_SMOOTHSTEP,
	ACLEXPR_MATH_SQRT,
	ACLEXPR_MATH_TAN,
	ACLEXPR_MATH_TANH,
	ACLEXPR_MATH_TRUNC,
	/** the screen-space derivatives. each is a CORE instruction (`OpDPdx`,
	 * `OpFwidth`, ...), not an extinst: they share the math lane's operand
	 * cast and width policy, but the carve emits the plain instruction
	 * instead of `OpExtInst`. `fwidth` has a clang spelling
	 * (`__builtin_spirv_fwidth`); the rest are this project's `aclspv_`
	 * builtins, declared by the user for their signature. */
	ACLEXPR_MATH_FWIDTH,
	ACLEXPR_MATH_DPDX,
	ACLEXPR_MATH_DPDY,
	ACLEXPR_MATH_DPDX_FINE,
	ACLEXPR_MATH_DPDY_FINE,
	ACLEXPR_MATH_FWIDTH_FINE,
	ACLEXPR_MATH_DPDX_COARSE,
	ACLEXPR_MATH_DPDY_COARSE,
	ACLEXPR_MATH_FWIDTH_COARSE
};

/** one spelling -> one extinst instruction and its shared operation. */
struct aclexpr_math_entry {
	const char*		m_name;
	aclspv_wrd_t		m_inst;
	enum ACLEXPR_MATH_	m_op;
	aclspv_id_t		m_expected;
	unsigned char		m_arity;
};

/** host fold for a scalar literal.  The arguments are already decoded to
 * f32; an f16 result is encoded back to binary16 by the caller. */
aclspv_bool_t aclexpr_math_fold(
		enum ACLEXPR_MATH_	c_op,
		const float*		c_arg,
		float* ae2f_restrict	rw
		);

/** true when operand `c_idx` is a float converted to the result type.
 * Ldexp takes an integer exponent; Frexp and Modf write through a pointer. */
aclspv_bool_t aclexpr_math_slot_float(
		enum ACLEXPR_MATH_	c_op,
		aclspv_wrd_t		c_idx
		);

/** true when `c_op` is one of the screen-space derivatives, whose lowering is
 * a CORE instruction (`OpDPdx`, `OpFwidth`, ...) rather than an `OpExtInst`.
 * these take one float operand and cast it to the result type like the rest
 * of the lane, but the carve emits the plain instruction and imports no
 * extension. */
aclspv_bool_t aclexpr_math_is_deriv(enum ACLEXPR_MATH_ c_op);

/** the shared math visit: match the callee against one lane's table and push
 * the math scale for its arguments. */
aclexpr_visit_lbl_t aclexpr_math_visit(
		CXCursor				c_cur,
		struct aclexpr_visit_data* ae2f_restrict	rdwr_data,
		aclexpr_visit_lbl_t			c_lbl_success,
		aclexpr_visit_lbl_t			c_lbl_fail,
		aclexpr_visit_lbl_t			c_lbl_pass,
		const struct aclexpr_math_entry*		c_table,
		size_t					c_count,
		aclspv_wrd_t				c_opcode
		);

/** the shared carve: operand conversion, width policy, scalar literal fold,
 * then OpExtInst for the rest.  `c_set` is the already imported extinst set. */
aclspv_bool_t aclexpr_math_carve(
		enum ACLEXPR_MATH_		c_op,
		aclspv_wrd_t			c_inst,
		aclspv_id_t			c_set,
		struct aclexpr_visit_data* ae2f_restrict	rdwr_data,
		aclspv_wrd_t* ae2f_restrict	rdwr_prv_idval,
		aclexpr_opbincfg_extra* ae2f_restrict	rdwr_prv_extra,
		aclspv_wrd_t* ae2f_restrict	rdwr_lst_scale_buf,
		aclexpr_opbincfg_extra* ae2f_restrict	rdwr_lst_extra,
		acltrl_t* ae2f_restrict		r_ltrl
		);

#endif
