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

#include "./coopcvrtuse.h"

#include <aclexpr/carve/coopcvrt.h>

#include <aclexpr/carve/util.h>

#include <aclty.h>
#include <aclcur/common.h>
#include <aclcur/op.h>
#include <aclctx/err.h>

#include <aclutil/emitx.h>
#include <aclexpr/carve/cooprule.h>

#include <aclctx/capability.h>
#include <aclctx/extension.h>

#include <util/log.h>

/** the use values the extension names. */
enum {
	S_USE_A		= 0,
	S_USE_B		= 1,
	S_USE_ACC	= 2
};

aclspv_bool_t aclexpr_carve1_coopcvrtuse(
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
	const aclspv_bool_t			TRANSPOSE
		= (aclspv_bool_t)!!rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_SPECCONSTANTOP];
	aclspv_id_t				ID;

	/** the whole rule set lives in one place: this surface only picks whether
	 * the component may change (a use conversion allows the signedness-only
	 * change) and whether the instruction transposes. */
	/* the shared carve answers ACLEXPR_CARVE_OK (0) on success */
	if(aclexpr_carve_coop_cvrtuse(
				TY_ARG, TY_RES, ARG, TRANSPOSE, ACLCOOP_CVRT_SIGNEDNESS, 0, &ID, rdwr_lst_extra[0].m_cursor, CTX(rdwr_data))
			!= ACLEXPR_CARVE_OK)
		return ACLEXPR_CARVE_NO;

	*rdwr_prv_idval = ID;
	*rdwr_prv_extra = rdwr_lst_extra[0];
	rdwr_prv_extra->m_type_original = TY_RES;
	rdwr_prv_extra->m_mask_literal = 0;

	return ACLEXPR_CARVE_OK;
}
