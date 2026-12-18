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

#include "../../entp.h"
#include "./args.h"
#include "./cfg.h"
#include "../../body.h"
#include "../../../dtor.h"

#include <aclty.h>
#include <aclval.h>
#include <aclmem.h>
#include <aclctx/err.h>
#include <aclctx/id.h>

#include <aclcur/common.h>
#include <aclctx/capability.h>

#include <aclutil/emitx.h>
#include <aclsym/entp.h>
#include <aclutil/scale.h>
#include <util/log.h>
#include <acldiag/loc.h>

#include <ae2f/pat/dbg.h>

enum CXChildVisitResult aclemit_fndecl_entp_vk(		CXCursor h_cur,
		CXCursor h_parent,
		CXClientData h_ctx
		) {
	h_aclspv_ctx_t	ctx = h_ctx;
	aclsym_entp_t	entp = {0, };
	struct aclemit_fndecl_entp_arg_data_vk DATA;
	const CXType	FN_TY = clang_getCursorType(h_parent);
	const int NPARAMS = clang_Cursor_getNumArguments(h_parent);

	ae2fpat_assertassume(ctx);

	aclmemzero(&DATA, sizeof(DATA));
	DATA.m_ctx = ctx;
	DATA.m_idx_entp_buf_count = ctx->m_count.m_entp;
	DATA.m_idx_entp_cnt = ctx->m_count.m_entp;

	if(NPARAMS < 0) {
		acldiag_reject_cursor_point(ctx, h_parent
				, ACLSPV_DIAG_CODE_MET_INVAL_ENTP_ARGS
				, "the Vulkan entry point has an invalid argument list"
				, (aclspv_wrd_t)(sizeof(
						"the Vulkan entry point has an invalid argument list") - 1u));
		return CXChildVisit_Break;
	}

	if(clang_getResultType(FN_TY).kind != CXType_Void) {
		err_puts("an entry point must return void");
		_aclctx_err(ctx, ACLSPV_COMPILE_UNHANDLED);
		return CXChildVisit_Break;
	}

	entp = aclemit_fndecl_entp_cfg_vk(h_parent, ctx);

	if(!entp.m_id) {
		/** config/reject skipped this entry: keep visiting the rest. */
		if(aclspv_compile_is_abort(ctx->m_err))
			return CXChildVisit_Break;
		return CXChildVisit_Continue;
	}

	entp.m_mark = (aclspv_wrd_t)clang_hashCursor(h_parent);
	aclctx_err_check(ctx)
		return CXChildVisit_Break;

	clang_visitChildren(h_parent, aclemit_fndecl_entp_arg_vk, &DATA);

	ae2f_ifezerr(aclctx_add_capability_by_flag(ctx, SpvCapabilityShader)) {
		_aclctx_err(ctx, ACLSPV_COMPILE_UNHANDLED);
		return CXChildVisit_Break;
	}

	aclctx_err_check(ctx)
		return CXChildVisit_Break;

	{
		const aclspv_id_t	id_void_func = aclty_mk_fn(
				aclty_mk_default(
					ACLSPV_ID_VOID
					, ctx
					)
				, ctx
				);

		ae2f_ifezerr(id_void_func) {
			_aclctx_err(ctx, ACLSPV_COMPILE_ALLOC_FAILED);
			return CXChildVisit_Break;
		}

		ae2f_ifezerr(ctx->m_count.m_fndef = aclutil_emitx_5(
					&ctx->m_section.m_fndef
					, ctx->m_count.m_fndef
					, SpvOpFunction
					, ACLSPV_ID_VOID
					, entp.m_id
					, 0
					, aclty_type_id(id_void_func, ctx)
					)) {
			return CXChildVisit_Break;
		}
	}

	ae2f_ifnezerr_strict(s_aclmem_cgrow2(
				&ctx->m_fnlist.m_entp
				, (ctx->m_fnlist.m_num_entp + 1)
				, sizeof(entp)
				, ACLSPV_COMPILE_ALLOC_FAILED
				)) return CXChildVisit_Break;

	((aclsym_entp_t* ae2f_restrict)ctx->m_fnlist.m_entp.m_p)
		[ctx->m_fnlist.m_num_entp++] = entp;

	{
		aclspv_bool_t			c_is_const = 0;
		aclspv_bool_t			c_is_pure = 0;
		enum CXChildVisitResult		ret;
		aclsym_entp_t* ae2f_restrict	p_entp;

		aclemit_dtor_begin(h_ctx);

		if(!aclemit_dtor_push(h_ctx))
			return CXChildVisit_Break;

		ret = aclemit_fndecl_bodycfg(
				h_cur
				, h_parent
				, h_ctx
				, &c_is_const
				, &c_is_pure
				);

		/** an entry point has no function symbol: the purity snapshot,
		 * taken while the cursor arena was alive, lives on its own record. */
		p_entp = ctx->m_fnlist.m_num_entp
			? &((aclsym_entp_t* ae2f_restrict)ctx->m_fnlist.m_entp.m_p)
				[ctx->m_fnlist.m_num_entp - 1]
			: 0;

		if(p_entp) {
			if(c_is_const)
				p_entp->m_flag0 |= aclsym_fn_flag0(ACLSYM_FN_FLAG0_CONST);
			if(c_is_pure)
				p_entp->m_flag0 |= aclsym_fn_flag0(ACLSYM_FN_FLAG0_PURE);
		}

		return ret;
	}

	ae2f_unreachable();
}

