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

#include "./bitcast_extract.h"

#include <aclty.h>
#include <aclcur/common.h>
#include <aclcur/op.h>
#include <aclctx/err.h>

#include <aclctx/capability.h>
#include <aclctx/extension.h>

#include "../util.h"

#include <util/log.h>

aclspv_bool_t aclexpr_carve2_bitcast_extract(
		struct aclexpr_visit_data	ae2fcc_arg_sarr_restrict(rdwr_data, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_prv_idval, 1),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_prv_extra, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + 2),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_lst_extra, 2),
		ae2f_unused acltrl_t		ae2fcc_arg_sarr_restrict(r_ltrl, 1)
		) {
	const aclspv_id_t			TY_RES = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID];
	const aclspv_id_t			TY_BASE = rdwr_lst_extra[0].m_type_original;
	const aclspv_id_t			TY_OFF = rdwr_lst_extra[1].m_type_original;
	const aclspv_id_t			BASE = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END];
	const aclspv_id_t			OFF = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + 1];
	struct aclexpr_carve_num			RES;
	struct aclexpr_carve_num			BSE;
	aclspv_id_t				ID;

	ae2f_ifezerr(TY_RES) {
		err_puts("[carve2::bitcast_extract] no result type");
		return ACLEXPR_CARVE_NO;
	}

	ae2f_ifezerr(TY_BASE) {
		err_puts("[carve2::bitcast_extract] no base type");
		return ACLEXPR_CARVE_NO;
	}

	ae2f_ifezerr(TY_OFF) {
		err_puts("[carve2::bitcast_extract] no offset type");
		return ACLEXPR_CARVE_NO;
	}

	unless(aclexpr_carve_num_info(TY_RES, CTX(rdwr_data), &RES)
			&& aclexpr_carve_num_info(TY_BASE, CTX(rdwr_data), &BSE)) {
		err_puts("[carve2::bitcast_extract] the types are not numeric scalars or vectors");
		_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED);
		return ACLEXPR_CARVE_NO;
	}

	/** "Result Type must be a scalar or vector of numerical type with the
	 * same number of components as Base": the extract re-types ONE component
	 * per component, so a whole scalar cannot become a vector. */
	if(RES.m_dim != BSE.m_dim) {
		err_puts("[carve2::bitcast_extract] the component counts differ");
		_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED);
		return ACLEXPR_CARVE_NO;
	}

	/** "Base must ... have a bit width greater than that of Result Type": an
	 * extract that keeps the width has no field to read — that is
	 * OpBitcast's job, not this instruction's. */
	if(BSE.m_width <= RES.m_width) {
		err_puts("[carve2::bitcast_extract] the base is not wider than the result");
		_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED);
		return ACLEXPR_CARVE_NO;
	}

	/** "Offset must be a scalar integer type". the instruction CONSUMES it
	 * as unsigned, so a signed i32 is admitted exactly as u32 is; what the
	 * lane refuses is a width or a shape the instruction has no space for. */
	if(TY_OFF >= (aclspv_id_t)ACLSPV_ID_END
			|| !aclty_is_sclr_int((aclty_sclr_t)TY_OFF)) {
		err_puts("[carve2::bitcast_extract] the offset is not a scalar integer");
		_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED);
		return ACLEXPR_CARVE_NO;
	}

	unless(BASE && OFF) {
		err_puts("[carve2::bitcast_extract] an operand value is missing");
		return ACLEXPR_CARVE_NO;
	}

	/** the bit field falls outside the base only when the caller's own
	 * offset says so, and spir-v leaves that result UNDEFINED rather than
	 * invalid — so nothing is checked against the base's width here. */
	ae2f_ifezerr(ID = aclcur_cfg_op2(
				0
				, SpvOpBitcastExtractEXT
				, TY_RES
				, BASE
				, OFF
				, CTX(rdwr_data))) {
		err_puts("[carve2::bitcast_extract] the bit field could not be emitted");
		return ACLEXPR_CARVE_NO;
	}

	ae2f_ifezerr(aclctx_add_capability_by_flag(
				CTX(rdwr_data), SpvCapabilityBitcastExtractEXT))
		return ACLEXPR_CARVE_NO;

	ae2f_ifezerr(aclctx_add_extension_by_flag(
				CTX(rdwr_data), "SPV_EXT_ocp_microscaling_types"))
		return ACLEXPR_CARVE_NO;

	*rdwr_prv_idval = ID;
	*rdwr_prv_extra = rdwr_lst_extra[0];
	rdwr_prv_extra->m_type_original = TY_RES;
	rdwr_prv_extra->m_mask_literal = 0;

	return ACLEXPR_CARVE_OK;
}
