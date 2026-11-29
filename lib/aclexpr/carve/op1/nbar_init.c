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

#include "./nbar_init.h"

#include <aclexpr/carve/util.h>
#include <aclexpr.h>

#include <aclty.h>
#include <aclcur/common.h>
#include <aclcur/op.h>
#include <aclctx/err.h>

#include <util/log.h>

aclspv_bool_t aclexpr_carve1_nbar_init(
		struct aclexpr_visit_data	ae2fcc_arg_sarr_restrict(rdwr_data, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_prv_idval, 1),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_prv_extra, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + 2),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_lst_extra, 1),
		ae2f_unused acltrl_t		ae2fcc_arg_sarr_restrict(r_ltrl, 1)
		) {
	const aclspv_id_t			TY_RES	= rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID];
	const aclspv_id_t			TY_CNT	= rdwr_lst_extra[0].m_type_original;
	aclspv_id_t				CNT	= rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END];
	const aclty_t* const ae2f_restrict	P_RES	= aclty_find(TY_RES, CTX(rdwr_data));
	aclspv_id_t				ID;

	unless(P_RES && P_RES->m_class == ACLTY_NBAR) {
		err_puts("[carve1::nbar_init] the declared result is not a named barrier");
		_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
		return ACLEXPR_CARVE_NO;
	}

	/** the subgroup count is one UNSIGNED 32-bit integer. `NamedBarrier`
	 * requires the Kernel capability, and a Kernel module forbids signed
	 * integer types — so a signed count would be a module a validator
	 * rejects, and it is refused here instead. */
	unless(aclty_is_sclr_uint(TY_CNT) && aclty_get_sclr_width(TY_CNT) == 32) {
		err_puts("[carve1::nbar_init] the subgroup count is not an unsigned 32-bit integer");
		_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
		return ACLEXPR_CARVE_NO;
	}

	unless(CNT) {
		err_puts("[carve1::nbar_init] no subgroup count value");
		return ACLEXPR_CARVE_NO;
	}

	/** NOT deduplicated: two initialisations make two barriers, even when
	 * their counts agree. */
	ae2f_ifezerr(ID = aclcur_cfg_op1n(
				0
				, SpvOpNamedBarrierInitialize
				, TY_RES
				, CNT
				, CTX(rdwr_data))) {
		err_puts("[carve1::nbar_init] the barrier could not be emitted");
		return ACLEXPR_CARVE_NO;
	}

	*rdwr_prv_idval = ID;
	*rdwr_prv_extra = rdwr_lst_extra[0];
	rdwr_prv_extra->m_type_original = TY_RES;
	rdwr_prv_extra->m_mask_literal = 0;

	return ACLEXPR_CARVE_OK;
}
