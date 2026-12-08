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

aclspv_bool_t aclexpr_carve_opn_glsl_math(
		struct aclexpr_visit_data	ae2fcc_arg_sarr_restrict(rdwr_data, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_prv_idval, 1),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_prv_extra, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + 3),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_lst_extra, 3),
		acltrl_t			ae2fcc_arg_sarr_restrict(r_ltrl, 1)
		) {
	const enum ACLEXPR_MATH_ OP
		= (enum ACLEXPR_MATH_)rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_SPECCONSTANTOP];
	aclspv_id_t SET = 0;

	/** a screen-space derivative is a CORE instruction: it needs no extinst
	 * set, so none is imported. */
	if(!aclexpr_math_is_deriv(OP)) {
		SET = aclctx_add_extinst_by_flag_cursor(
					rdwr_data->m_ctx, "GLSL.std.450"
					, rdwr_lst_extra[0].m_cursor);

		ae2f_ifezerr(SET) return ACLEXPR_CARVE_NO;
	}

	return aclexpr_math_carve(
			OP
			, rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESID]
			, SET
			, rdwr_data
			, rdwr_prv_idval
			, rdwr_prv_extra
			, rdwr_lst_scale_buf
			, rdwr_lst_extra
			, r_ltrl);
}
