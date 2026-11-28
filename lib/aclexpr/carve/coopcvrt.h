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

#ifndef	aclexpr_carve_coopcvrt_h
#define	aclexpr_carve_coopcvrt_h

#include <aclspv.h>
#include <aclctx/err.h>

/** emit `OpCooperativeMatrixConvertUseEXT` from `c_src_ty` to `c_dst_ty`.
 *
 * the two surfaces that reach it differ in what they ALLOW:
 *
 *  - `aclspv_mat_coop_cvrtuse`: the component may be the same, or an integer
 *    type differing only in signedness (`SPV_EXT_cooperative_matrix_maintenance1`
 *    relaxes the conversion that way).
 *  - `aclspv_mat_transpose`: a transpose is a conversion, so the component must
 *    stay the same — a component change belongs to
 *    <<aclspv_matcvrt,`aclspv_matcvrt`>>.
 *
 * every rule of the extension is checked here, once: the scope, the use
 * direction, the shape (mirrored when `c_transpose`), and — through
 * `cooprule.h` — what a specialization constant settles.
 *
 * @param c_transpose decorate the instruction with
 *        `CooperativeMatrixTransposeEXT`; the operand must then be an
 *        accumulator and the result A or B.
 * @param c_component how far the component may move.
 * @param c_component_op emit the COMPONENT conversion instruction
 *        (`Op[F,S,U]Convert` | `OpConvert*To*`) instead of the use conversion.
 *        a transpose decorates either.
 * */
/** how far the COMPONENT may move. */
typedef enum {
	/** the component must be the same one. */
	ACLCOOP_CVRT_SAME = 0,

	/** the same, or an integer differing only in signedness — the use
	 * conversion's own rule. */
	ACLCOOP_CVRT_SIGNEDNESS = 1,

	/** any numeric pair: the conversion instruction carries it
	 * (`OpFConvert`, `Op[SU]Convert`, `OpConvert[F][SU]To[F]`). */
	ACLCOOP_CVRT_CONVERT = 2
} aclcoop_cvrt_comp_t;

aclspv_bool_t aclexpr_carve_coop_cvrtuse(
		aclspv_id_t		c_src_ty,
		aclspv_id_t		c_dst_ty,
		aclspv_id_t		c_src,
		aclspv_bool_t		c_transpose,
		aclcoop_cvrt_comp_t	c_component,
		aclspv_bool_t		c_component_op,
		aclspv_id_t* ae2f_restrict	r_id,
		h_aclspv_ctx_t		h_ctx
		);

#endif
