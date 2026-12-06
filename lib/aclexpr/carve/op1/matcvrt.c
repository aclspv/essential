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

#include "./matcvrt.h"

#include <aclexpr/carve/util.h>
#include <aclty.h>
#include <aclctx/err.h>

#include <aclexpr/carve/coopcvrt.h>

#include <aclctx/capability.h>
#include <aclctx/extension.h>
#include <aclutil/emitx.h>

#include <util/log.h>

aclspv_bool_t aclexpr_carve1_matcvrt(
		struct aclexpr_visit_data	ae2fcc_arg_sarr_restrict(rdwr_data, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_prv_idval, 1),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_prv_extra, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + 2),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_lst_extra, 1),
		ae2f_unused acltrl_t		ae2fcc_arg_sarr_restrict(r_ltrl, 1)
		) {
	const aclspv_id_t			TY_DST = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID];
	const aclspv_id_t			TY_SRC = rdwr_lst_extra[0].m_type_original;
	const aclspv_id_t			X = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END];
	const aclty_t* const ae2f_restrict	P_DST = aclty_find(TY_DST, CTX(rdwr_data));
	const aclty_t* const ae2f_restrict	P_SRC = aclty_find(TY_SRC, CTX(rdwr_data));
	const aclspv_bool_t			TRANSPOSE
		= (aclspv_bool_t)!!rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_SPECCONSTANTOP];

	unless(P_DST && P_DST->m_class == ACLTY_MAT) {
		err_puts("[carve1::matcvrt] the call's result is not a matrix");
		_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED);
		return ACLEXPR_CARVE_NO;
	}

	unless(P_SRC && P_SRC->m_class == ACLTY_MAT) {
		err_puts("[carve1::matcvrt] the operand is not a matrix");
		_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED);
		return ACLEXPR_CARVE_NO;
	}

	unless(X) {
		err_puts("[carve1::matcvrt] no operand value");
		_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED);
		return ACLEXPR_CARVE_NO;
	}

	/** two ids for one type: the conversion re-types and emits nothing — the
	 * type layer collapses every c spelling of one SPIR-V type into one id. */
	if(TY_SRC != TY_DST) {
		aclspv_id_t ID;

		/** `SPV_EXT_cooperative_matrix_maintenance1` relaxes the conversion
		 * between TWO cooperative matrices: the component may change — that is
		 * what the instruction names, across the kinds too — and the USE may
		 * change with it. every rule of it lives in ONE place, the carve
		 * <<aclspv_mat_coop_cvrtuse,`aclspv_mat_coop_cvrtuse`>> shares; this
		 * surface only says how far the component may move. */
		unless(P_SRC->m_info.m_mat.m_coop && P_DST->m_info.m_mat.m_coop) {
			err_puts("[carve1::matcvrt] the two matrices are not the same type");
			_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED);
			return ACLEXPR_CARVE_NO;
		}

		if(aclexpr_carve_coop_cvrtuse(
					TY_SRC, TY_DST, X, TRANSPOSE
					, ACLCOOP_CVRT_CONVERT, 1
					, &ID, rdwr_lst_extra[0].m_cursor, CTX(rdwr_data))
				!= ACLEXPR_CARVE_OK)
			return ACLEXPR_CARVE_NO;

		*rdwr_prv_idval = ID;
		*rdwr_prv_extra = rdwr_lst_extra[0];
		rdwr_prv_extra->m_type_original = TY_DST;
		rdwr_prv_extra->m_mask_literal = 0;

		return ACLEXPR_CARVE_OK;
	}

	*rdwr_prv_idval = X;
	*rdwr_prv_extra = rdwr_lst_extra[0];
	rdwr_prv_extra->m_type_original = TY_DST;
	rdwr_prv_extra->m_mask_literal = 0;

	return ACLEXPR_CARVE_OK;
}
