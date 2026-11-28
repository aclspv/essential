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

#include "./mattranspose.h"

#include <aclexpr/carve/coopcvrt.h>

#include <aclexpr/carve/util.h>

#include <aclty.h>
#include <aclcur/common.h>
#include <aclcur/op.h>
#include <aclctx/err.h>

#include <util/log.h>

aclspv_bool_t aclexpr_carve1_mattranspose(
		struct aclexpr_visit_data	ae2fcc_arg_sarr_restrict(rdwr_data, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_prv_idval, 1),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_prv_extra, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + 2),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_lst_extra, 1),
		ae2f_unused acltrl_t		ae2fcc_arg_sarr_restrict(r_ltrl, 1)
		) {
	const aclspv_id_t			TY_RES = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID];
	const aclspv_id_t			TY_ARG = rdwr_lst_extra[0].m_type_original;
	const aclspv_id_t			ARG = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END];
	const aclty_t* const ae2f_restrict	P_RES = aclty_find(TY_RES, CTX(rdwr_data));
	const aclty_t* const ae2f_restrict	P_ARG = aclty_find(TY_ARG, CTX(rdwr_data));
	aclspv_id_t				ID;

	unless(P_ARG && P_ARG->m_class == ACLTY_MAT) {
		err_puts("[carve1::mattranspose] the operand is not a matrix");
		_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
		return ACLEXPR_CARVE_NO;
	}

	/** a COOPERATIVE matrix transposes through the extension that has an
	 * instruction for it: `OpCooperativeMatrixConvertUseEXT` decorated with
	 * `CooperativeMatrixTransposeEXT`. that is a USE CONVERSION — the operand
	 * must be an accumulator and the result A or B — so the declaration has to
	 * say so; a transpose that keeps the use has no instruction at all.
	 *
	 * the use change is IMPLICIT here, which is why the caller can forbid it:
	 * `ACLSPV_CTX_FLAG0_MAT_COOP_NO_TRANSPOSE_IMPLICIT` sends them to
	 * `aclspv_mat_coop_cvrtuse` with the annotation instead. */
	if(P_ARG->m_info.m_mat.m_coop) {
		if(CTX(rdwr_data)->m_usrcfg.m_flag0
				& (aclspv_wrd_t)ACLSPV_CTX_FLAG0_MAT_COOP_NO_TRANSPOSE_IMPLICIT) {
			err_puts("[carve1::mattranspose] a cooperative transpose lowers to a "
					"USE conversion and this context forbids the implicit change: "
					"write aclspv_mat_coop_cvrtuse with the "
					"aclspv_mat_coop_transpose annotation instead");
			_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
			return ACLEXPR_CARVE_NO;
		}

		if(aclexpr_carve_coop_cvrtuse(
					TY_ARG, TY_RES, ARG, 1, ACLCOOP_CVRT_SAME, 0, &ID, CTX(rdwr_data))
				!= ACLEXPR_CARVE_OK)
			return ACLEXPR_CARVE_NO;

		*rdwr_prv_idval = ID;
		*rdwr_prv_extra = rdwr_lst_extra[0];
		rdwr_prv_extra->m_type_original = TY_RES;
		rdwr_prv_extra->m_mask_literal = 0;

		return ACLEXPR_CARVE_OK;
	}

	unless(P_RES && P_RES->m_class == ACLTY_MAT) {
		err_puts("[carve1::mattranspose] the declared result is not a matrix");
		_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
		return ACLEXPR_CARVE_NO;
	}

	unless(!P_RES->m_info.m_mat.m_coop) {
		err_puts("[carve1::mattranspose] a cooperative matrix has no OpTranspose");
		_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
		return ACLEXPR_CARVE_NO;
	}

	/** a transpose moves entries: the component is shared, and the sides are
	 * swapped. anything else is a different operation written by mistake. */
	unless(P_RES->m_info.m_mat.m_type == P_ARG->m_info.m_mat.m_type) {
		err_puts("[carve1::mattranspose] the component types differ");
		_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
		return ACLEXPR_CARVE_NO;
	}

	unless(P_RES->m_info.m_mat.m_num_rows == P_ARG->m_info.m_mat.m_num_cols
			&& P_RES->m_info.m_mat.m_num_cols == P_ARG->m_info.m_mat.m_num_rows) {
		err_puts("[carve1::mattranspose] the declared result is not the operand's mirror shape");
		_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
		return ACLEXPR_CARVE_NO;
	}

	unless(ARG) {
		err_puts("[carve1::mattranspose] no operand value");
		return ACLEXPR_CARVE_NO;
	}

	ae2f_ifezerr(ID = aclcur_cfg_op1(
				0
				, SpvOpTranspose
				, TY_RES
				, ARG
				, CTX(rdwr_data))) {
		err_puts("[carve1::mattranspose] the transpose could not be emitted");
		return ACLEXPR_CARVE_NO;
	}

	*rdwr_prv_idval = ID;
	*rdwr_prv_extra = rdwr_lst_extra[0];
	rdwr_prv_extra->m_type_original = TY_RES;
	rdwr_prv_extra->m_mask_literal = 0;

	return ACLEXPR_CARVE_OK;
}
