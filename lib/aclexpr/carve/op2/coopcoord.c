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

#include "./coopcoord.h"

#include <aclexpr/carve/util.h>

#include <aclty.h>
#include <aclcur/common.h>
#include <aclcur/op.h>
#include <aclctx/err.h>

#include <aclutil/capability.h>
#include <aclutil/extension.h>

#include <util/log.h>

aclspv_bool_t aclexpr_carve2_coopcoord(
		struct aclexpr_visit_data	ae2fcc_arg_sarr_restrict(rdwr_data, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_prv_idval, 1),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_prv_extra, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + 2),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_lst_extra, 2),
		ae2f_unused acltrl_t		ae2fcc_arg_sarr_restrict(r_ltrl, 1)
		) {
	const aclspv_id_t			TY_RES = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID];
	const aclspv_id_t			TY_MAT = rdwr_lst_extra[0].m_type_original;
	const aclspv_id_t			TY_IDX = rdwr_lst_extra[1].m_type_original;
	const aclspv_id_t			MAT = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END];
	const aclspv_id_t			IDX = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + 1];
	const aclty_t* const ae2f_restrict	P_RES = aclty_find(TY_RES, CTX(rdwr_data));
	const aclty_t* const ae2f_restrict	P_MAT = aclty_find(TY_MAT, CTX(rdwr_data));
	aclspv_id_t				ID;

	unless(P_MAT && P_MAT->m_class == ACLTY_MAT && P_MAT->m_info.m_mat.m_coop) {
		err_puts("[carve2::coopcoord] the operand is not a cooperative matrix");
		_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
		return ACLEXPR_CARVE_NO;
	}

	/** the result: a vector of TWO 32-bit integers. */
	unless(P_RES && P_RES->m_class == ACLTY_VEC) {
		err_puts("[carve2::coopcoord] the declared result is not a vector");
		_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
		return ACLEXPR_CARVE_NO;
	}

	{
		const struct aclutil_cxtp_veccfg_t V
			= aclty_get_veccfg(TY_RES, CTX(rdwr_data));

		unless(V.m_num == 2
				&& aclty_is_sclr_int(V.m_ty_elm)
				&& aclty_get_sclr_width(V.m_ty_elm) == 32) {
			err_puts("[carve2::coopcoord] the result is not a two-component 32-bit integer vector");
			_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
			return ACLEXPR_CARVE_NO;
		}
	}

	/** the index: one 32-bit integer. */
	unless(aclty_is_sclr_int(TY_IDX) && aclty_get_sclr_width(TY_IDX) == 32) {
		err_puts("[carve2::coopcoord] the index is not a 32-bit integer");
		_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
		return ACLEXPR_CARVE_NO;
	}

	unless(MAT && IDX) {
		err_puts("[carve2::coopcoord] an operand value is missing");
		return ACLEXPR_CARVE_NO;
	}

	ae2f_ifezerr(ID = aclcur_cfg_op2(
				0
				, SpvOpCooperativeMatrixGetCoordinateEXT
				, TY_RES
				, MAT
				, IDX
				, CTX(rdwr_data))) {
		err_puts("[carve2::coopcoord] the coordinate could not be emitted");
		return ACLEXPR_CARVE_NO;
	}

	ae2f_ifezerr(aclutil_add_capability_by_flag(
				CTX(rdwr_data), SpvCapabilityCooperativeMatrixGetCoordinateEXT))
		return ACLEXPR_CARVE_NO;

	ae2f_ifezerr(aclutil_add_extension_by_flag(
				CTX(rdwr_data), "SPV_EXT_cooperative_matrix_maintenance1"))
		return ACLEXPR_CARVE_NO;

	*rdwr_prv_idval = ID;
	*rdwr_prv_extra = rdwr_lst_extra[0];
	rdwr_prv_extra->m_type_original = TY_RES;
	rdwr_prv_extra->m_mask_literal = 0;

	return ACLEXPR_CARVE_OK;
}
