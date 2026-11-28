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

#include "./matdiag.h"

#include <aclexpr/carve/util.h>
#include <aclty.h>
#include <aclctx/err.h>

#include <util/log.h>

aclspv_bool_t aclexpr_carve1_matdiag(
		struct aclexpr_visit_data	ae2fcc_arg_sarr_restrict(rdwr_data, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_prv_idval, 1),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_prv_extra, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + 2),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_lst_extra, 1),
		ae2f_unused acltrl_t		ae2fcc_arg_sarr_restrict(r_ltrl, 1)
		) {
	const aclspv_id_t			TY_MAT = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID];
	const aclty_t* const ae2f_restrict	P_MAT = aclty_find(TY_MAT, CTX(rdwr_data));
	aclspv_id_t				X = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END];
	acltrl_t				LIT = rdwr_lst_extra[0].m_literal;
	enum ACLEXPR_RET_			R;

	unless(P_MAT && P_MAT->m_class == ACLTY_MAT) {
		err_puts("[carve1::matdiag] the call's result is not a matrix");
		return ACLEXPR_CARVE_NO;
	}

	unless(X) {
		err_puts("[carve1::matdiag] no operand value");
		return ACLEXPR_CARVE_NO;
	}

	/** the diagonal build is the arithmetic cast's matrix lane. */
	R = aclexpr_arithmetic_cast(
			X
			, rdwr_lst_extra[0].m_type_original
			, rdwr_lst_extra[0].m_mask_literal
			, rdwr_lst_extra[0].m_literal
			, &X
			, TY_MAT
			, &LIT
			, CTX(rdwr_data));

	switch(R) {
		default:
		case ACLEXPR_RET_FAILURE:
		case ACLEXPR_RET_NOT_THE_CASE:
			err_puts("[carve1::matdiag] the diagonal build failed");
			return ACLEXPR_CARVE_NO;

		case ACLEXPR_RET_SUCCESS_LITERAL:
		case ACLEXPR_RET_SUCCESS_CONSTANT:
		case ACLEXPR_RET_SUCCESS:
			break;
	}

	*rdwr_prv_idval = X;
	*rdwr_prv_extra = rdwr_lst_extra[0];
	rdwr_prv_extra->m_type_original = TY_MAT;
	rdwr_prv_extra->m_mask_literal = 0;

	return ACLEXPR_CARVE_OK;
}
