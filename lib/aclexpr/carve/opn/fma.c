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

#include "./fma.h"

#include <aclexpr/carve/util.h>
#include <aclutil/extinst.h>

#include <aclty.h>
#include <aclty/simd/cls.h>

#include <spirv/unified1/GLSL.std.450.h>
#include <aclcur/common.h>
#include <aclcur/opX.h>
#include <aclctx/err.h>

#include <util/log.h>

aclspv_bool_t aclexpr_carve_opn_fma(
		struct aclexpr_visit_data	ae2fcc_arg_sarr_restrict(rdwr_data, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_prv_idval, 1),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_prv_extra, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + 2),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_lst_extra, 2),
		ae2f_unused acltrl_t		ae2fcc_arg_sarr_restrict(r_ltrl, 1)
		) {
	const aclspv_id_t	TY = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID];
	aclspv_id_t		OPS[3];
	aclspv_id_t		SET_ID;
	aclspv_id_t		ID;
	aclspv_wrd_t		I;

	/** the fused product is a float operation on a scalar or vector float. */
	unless(aclty_is_simd_flt(TY, CTX(rdwr_data))) {
		err_puts("[carve::fma] the operands are not floating-point");
		_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
		return ACLEXPR_CARVE_NO;
	}

	ae2f_ifezerr(SET_ID = aclutil_glsl_extinst(CTX(rdwr_data)))
		return ACLEXPR_CARVE_NO;

	for(I = 0; I < 3; ++I)
		OPS[I] = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + I];

	ae2f_ifezerr(ID = aclcur_cfg_extinst(
				0
				, TY
				, SET_ID
				, (aclspv_wrd_t)GLSLstd450Fma
				, OPS
				, 3
				, CTX(rdwr_data))) {
		err_puts("[carve::fma] the fused multiply-add failed");
		_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED_CARVE);
		return ACLEXPR_CARVE_NO;
	}

	*rdwr_prv_idval = ID;
	*rdwr_prv_extra = rdwr_lst_extra[0];
	rdwr_prv_extra->m_type_original = TY;
	rdwr_prv_extra->m_mask_literal = 0;

	return ACLEXPR_CARVE_OK;
}
