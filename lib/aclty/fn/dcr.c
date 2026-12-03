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


#include "./dcr.h"
#include <aclctx/err.h>
#include "../dcr.h"
#include "../implutil.h"
#include "../dcr/util.h"

#include <ae2f/pat/dbg.h>

aclty_t* aclty_cfg_fn_dcr(
		aclty_t* ae2f_restrict rdwr_fn,
		SpvDecoration c_decor,
		h_aclspv_ctx_t h_ctx) {
	aclty_t*	r = 0;

	ae2fpat_assertassumeunless(rdwr_fn) {
		_aclctx_err(h_ctx, ACLSPV_COMPILE_PRM_INVAL_NIL);
		return 0;
	}

	ae2fpat_assertassumeunless(rdwr_fn->m_class == ACLTY_FN) {
		_aclctx_err(h_ctx, ACLSPV_COMPILE_CXTP_TYINVL_STRUCT_DCR);
		return 0;
	}

	if(rdwr_fn->m_info.m_fn.m_dcr) {
		aclty_t* g;
		if((g = aclty_get_dcr(
						&__get_type_uniques(h_ctx)[rdwr_fn->m_info.m_fn.m_dcr]
						, (aclspv_wrd_t)c_decor
						, h_ctx)))
			return g;
	}

	{
		struct __ret ID;
		aclty_t TAR;
		aclmemzero(&TAR, sizeof(TAR));

		TAR.m_class	= ACLTY_DCR;
		TAR.m_info.m_dcr.m_op		= (aclspv_wrd_t)c_decor;
		TAR.m_info.m_dcr.m_nxt		= 0;

		ID = s_ret_new(h_ctx, &TAR, h_ctx->m_id++, 0);
		unless(ID.m_id)	return 0;

		r = aclty_find(ID.m_id, h_ctx);
	}

	ae2f_ifezerr(r)	return 0;

	++rdwr_fn->m_info.m_fn.m_num_dcr;
	unless(rdwr_fn->m_info.m_fn.m_dcr) {
		rdwr_fn->m_info.m_fn.m_dcr = (aclspv_wrd_t)(r - __get_type_uniques(h_ctx));
		return r;
	}

	return s_dcr_insert_invoke(
			(aclspv_wrd_t)c_decor
			, r
			, &(__get_type_uniques(h_ctx)[rdwr_fn->m_info.m_fn.m_dcr])
			, h_ctx
			);
}
