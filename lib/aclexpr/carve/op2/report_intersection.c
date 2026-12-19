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

#include "./report_intersection.h"

#include <aclty.h>
#include <aclcur/common.h>
#include <aclcur/op.h>
#include <aclctx/err.h>

#include <aclctx/capability.h>
#include <aclctx/extension.h>

#include <acldiag/loc.h>

#include "../util.h"

#include <util/log.h>

aclspv_bool_t aclexpr_carve2_report_intersection(
		struct aclexpr_visit_data	ae2fcc_arg_sarr_restrict(rdwr_data, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_prv_idval, 1),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_prv_extra, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + 2),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_lst_extra, 2),
		ae2f_unused acltrl_t		ae2fcc_arg_sarr_restrict(r_ltrl, 1)
		) {
	const h_aclspv_ctx_t			CTX = CTX(rdwr_data);
	const aclspv_id_t			TY_RES = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID];
	const aclspv_id_t			TY_HIT = rdwr_lst_extra[0].m_type_original;
	const aclspv_id_t			TY_KIND = rdwr_lst_extra[1].m_type_original;
	aclspv_id_t				HIT = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END];
	aclspv_id_t				KIND = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + 1];
	aclspv_id_t				ID;

	/** `OpReportIntersectionKHR` requires the IntersectionKHR execution model.
	 * a call in an entry point that names another model would emit a module
	 * the validator refuses. a plain helper carries no model (MAX) — the
	 * validator's call-graph check decides a helper's stage, not this. */
	if(CTX->m_exec_model != (aclspv_wrd_t)SpvExecutionModelMax
			&& CTX->m_exec_model != (aclspv_wrd_t)SpvExecutionModelIntersectionKHR) {
		acldiag_reject_cursor_point(CTX, rdwr_lst_extra[0].m_cursor
				, ACLSPV_DIAG_CODE_RAY_REPORT_STAGE_INVAL
				, "aclspv_report_intersection is for the IntersectionKHR stage only"
				, (aclspv_wrd_t)(sizeof(
					"aclspv_report_intersection is for the IntersectionKHR stage only") - 1u));
		return ACLEXPR_CARVE_NO;
	}

	ae2f_ifezerr(TY_RES) {
		err_puts("[carve2::report_intersection] no result type");
		return ACLEXPR_CARVE_NO;
	}

	ae2f_ifezerr(TY_HIT) {
		err_puts("[carve2::report_intersection] no hit type");
		return ACLEXPR_CARVE_NO;
	}

	ae2f_ifezerr(TY_KIND) {
		err_puts("[carve2::report_intersection] no hit kind type");
		return ACLEXPR_CARVE_NO;
	}

	/** "Result Type must be a Boolean": the call's result type is the
	 * instruction's result type. */
	unless(TY_RES == (aclspv_id_t)ACLSPV_ID_BOOL) {
		err_puts("[carve2::report_intersection] the result is not a bool");
		_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
		return ACLEXPR_CARVE_NO;
	}

	/** "Hit must be a 32-bit float scalar": the evaluator's own conversion
	 * lets the source write a `1.0` double literal or an integer and get
	 * the f32 the instruction wants. */
	unless(aclty_is_sclr_num((aclty_sclr_t)TY_HIT)) {
		err_puts("[carve2::report_intersection] the hit is not a numerical scalar");
		_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
		return ACLEXPR_CARVE_NO;
	}

	unless(HIT && KIND) {
		err_puts("[carve2::report_intersection] an operand value is missing");
		return ACLEXPR_CARVE_NO;
	}

	if(TY_HIT != (aclspv_id_t)ACLSPV_ID_F32) {
		if(aclexpr_carve_cast_to_ty((aclspv_id_t)ACLSPV_ID_F32
					, &HIT, &rdwr_lst_extra[0], CTX)) {
			err_puts("[carve2::report_intersection] the hit cannot convert to a 32-bit float scalar");
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
			return ACLEXPR_CARVE_NO;
		}
	}

	/** "Hit Kind must be a 32-bit unsigned integer scalar". */
	unless(aclty_is_sclr_int((aclty_sclr_t)TY_KIND)) {
		err_puts("[carve2::report_intersection] the hit kind is not an integer scalar");
		_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
		return ACLEXPR_CARVE_NO;
	}

	if(TY_KIND != (aclspv_id_t)ACLSPV_ID_U32) {
		if(aclexpr_carve_cast_to_ty((aclspv_id_t)ACLSPV_ID_U32
					, &KIND, &rdwr_lst_extra[1], CTX)) {
			err_puts("[carve2::report_intersection] the hit kind cannot convert to a 32-bit unsigned integer scalar");
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
			return ACLEXPR_CARVE_NO;
		}
	}

	ae2f_ifezerr(ID = aclcur_cfg_op2(
				0
				, SpvOpReportIntersectionKHR
				, TY_RES
				, HIT
				, KIND
				, CTX)) {
		err_puts("[carve2::report_intersection] the report could not be emitted");
		return ACLEXPR_CARVE_NO;
	}

	ae2f_ifezerr(aclctx_add_capability_by_flag(
				CTX, SpvCapabilityRayTracingKHR))
		return ACLEXPR_CARVE_NO;

	ae2f_ifezerr(aclctx_add_extension_by_flag(
				CTX, "SPV_KHR_ray_tracing"))
		return ACLEXPR_CARVE_NO;

	*rdwr_prv_idval = ID;
	*rdwr_prv_extra = rdwr_lst_extra[0];
	rdwr_prv_extra->m_type_original = TY_RES;
	rdwr_prv_extra->m_mask_literal = 0;

	return ACLEXPR_CARVE_OK;
}
