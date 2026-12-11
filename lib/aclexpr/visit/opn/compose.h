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
 * See the License for the full text, including LLVM Exceptions.
 */

#ifndef	aclexpr_visit_opn_compose_h
#define	aclexpr_visit_opn_compose_h

#include "../../op.h"
#include "../api.h"

#include <aclutil/scale.h>
#include <util/visitfromroot.h>
#include <aclutil/wrdemit.h>
#include <aclutil/builtin.h>

#include <aclty.h>
#include <aclmem.h>
#include <aclctx/err.h>

/** `aclspv_compose(a, b, ...)` -> `OpCompositeConstruct`.
 *
 * the declaration is the user's, marked `__attribute__((overloadable))`, so
 * one spelling serves every shape: the arguments are visited in call order and
 * the carve checks them against the call's RESULT type. the name is matched as
 * a PREFIX, so `aclspv_compose_f32x4` and `aclspv_compose` are the same lane.
 *
 * the result is the call's own type; it rides ACLEXPR_OPBINCFG_RESTYID. */
ae2f_inline_f static aclexpr_visit_lbl_t aclexpr_visit_opn_compose(
		const CXCursor				c_cur,
		struct aclexpr_visit_data* ae2f_restrict	rdwr_data,
		aclexpr_visit_lbl_t			c_lbl_success,
		aclexpr_visit_lbl_t			c_lbl_fail,
		aclexpr_visit_lbl_t			c_lbl_pass
		) {
	x_scale* ae2f_restrict		NEW_SCALE;
	aclspv_wrd_t* ae2f_restrict	VEC;
	CXString			SPL;
	aclspv_wrd_t			N;
	int				NARG;
	unsigned			i;

	if(c_cur.kind != CXCursor_CallExpr)
		return c_lbl_pass;

	SPL = clang_getCursorSpelling(c_cur);

	unless(aclutil_is_builtin_prefixed(SPL.data, "aclspv_compose")) {
		clang_disposeString(SPL);
		return c_lbl_pass;
	}

	clang_disposeString(SPL);

	NARG = clang_Cursor_getNumArguments(c_cur);

	/** the instruction has at least two constituents for a vector, and one
	 * for every other composite; a zero-constituent call has nothing to
	 * build here. the upper bound is the scale's operand capacity. */
	ae2f_ifnezerr_strict(NARG <= 0
			|| (aclspv_wrd_t)NARG > (aclspv_wrd_t)__ACLSPV_MAX_OPRND) {
		err_puts("[visit::opn::compose] constituent count out of range");
		_aclctx_err(rdwr_data->m_ctx, ACLSPV_COMPILE_UNHANDLED);
		return c_lbl_fail;
	}

	N = (aclspv_wrd_t)NARG;

	NEW_SCALE = mk_scale_from_vec(
			&rdwr_data->m_ctx->m_body.m_bootscale
			, (aclspv_wrd_t)(aclutil_count_to_sz(ACLEXPR_OPBINCFG_END + N)
				+ (sizeof(aclexpr_opbincfg_extra) * N))
			);
	ae2f_ifezerr(NEW_SCALE)
		return c_lbl_fail;

	VEC = get_buf_from_scale2(
			aclspv_wrd_t
			, &rdwr_data->m_ctx->m_body.m_bootscale
			, *NEW_SCALE);

	ae2f_ifezerr(VEC)
		return c_lbl_fail;

	VEC[ACLEXPR_OPBINCFG_NUMOPRND]		= N;
	VEC[ACLEXPR_OPBINCFG_SPECCONSTANTOP]	= 0;
	VEC[ACLEXPR_OPBINCFG_RESID]		= 0;
	VEC[ACLEXPR_OPBINCFG_OPCODE]		= ACLEXPR_OPN_COMPOSE;
	VEC[ACLEXPR_OPBINCFG_RESTYID]		= 0;

	aclmemzero(
			&VEC[ACLEXPR_OPBINCFG_END + N]
			, (aclspv_wrd_t)(sizeof(aclexpr_opbincfg_extra) * N));

	/** the result is the call's own type: the overload the frontend picked. */
	ae2f_ifezerr(VEC[ACLEXPR_OPBINCFG_RESTYID] = aclty_mk_by_cursor_default2(
				c_cur
				, rdwr_data->m_ctx))
		return c_lbl_fail;

	/** the scale is pushed by mk_scale_from_vec; the matching command
	 * counter is what OP_RECURSE would have pushed for a normal operator. */
	ae2f_ifnezerr_strict(s_aclmem_cgrow2(
				&rdwr_data->m_ctx->m_body.m_cmdcountstck
				, rdwr_data->m_num_cmdcounter + 1
				, sizeof(aclexpr_cmdcounterstckelm)
				, ACLSPV_COMPILE_ALLOC_FAILED))
		return c_lbl_fail;

	(void)++rdwr_data->m_num_cmdcounter;
	((aclexpr_cmdcounterstckelm* ae2f_restrict)
	 rdwr_data->m_ctx->m_body.m_cmdcountstck.m_p)
		[rdwr_data->m_num_cmdcounter - 1].m_count_oprnd = 0;

	for(i = 0; i < (unsigned)NARG; ++i) {
		const CXCursor ARG = clang_Cursor_getArgument(c_cur, i);

		ae2f_ifnezerr_strict(clang_Cursor_isNull(ARG)) {
			err_puts("[visit::opn::compose] a constituent is missing");
			_aclctx_err(rdwr_data->m_ctx, ACLSPV_COMPILE_UNHANDLED);
			return c_lbl_fail;
		}

		(void)aclutil_visitfromroot(ARG, aclexpr_visit, rdwr_data);

		aclctx_err_check(rdwr_data->m_ctx)
			return c_lbl_fail;
	}

	return c_lbl_success;
}

#endif
