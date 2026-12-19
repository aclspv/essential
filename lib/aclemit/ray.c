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

#include "./ray.h"

#include <aclctx/err.h>
#include <aclctx/capability.h>
#include <aclctx/extension.h>

#include <aclcur/common.h>
#include <aclcur/op.h>

#include <aclutil/builtin.h>
#include <acldiag/loc.h>

#include <string.h>

/** one terminator builtin and the instruction it emits. matched by PREFIX,
 * like every lowered name: a suffix names the user's shape. */
struct s_ray_term {
	const char*	m_name;
	enum SpvOp_	m_op;
};

static const struct s_ray_term S_TERM[] = {
	{ "aclspv_ignore_intersection",	SpvOpIgnoreIntersectionKHR },
	{ "aclspv_terminate_ray",	SpvOpTerminateRayKHR }
};

#define	S_TERM_NUM	((aclspv_wrd_t)(sizeof(S_TERM) / sizeof(S_TERM[0])))

static const struct s_ray_term* s_term_find(const char* c_name) {
	aclspv_wrd_t i;

	ae2f_ifezerr(c_name) return 0;

	for(i = 0; i < S_TERM_NUM; ++i)
		if(aclutil_is_builtin_prefixed(c_name, S_TERM[i].m_name))
			return &S_TERM[i];

	return 0;
}

aclspv_bool_t aclemit_ray_is_term(CXCursor c_cur) {
	CXString	SPL;
	aclspv_bool_t	RET;

	unless((aclspv_cxcurkind_t)clang_getCursorKind(c_cur) == CXCursor_CallExpr)
		return 0;

	SPL = clang_getCursorSpelling(c_cur);
	RET = (aclspv_bool_t)(s_term_find((const char*)SPL.data) != 0);
	clang_disposeString(SPL);

	return RET;
}

aclspv_bool_t aclemit_ray_term(CXCursor c_cur, h_aclspv_ctx_t h_ctx) {
	const struct s_ray_term*	p_term;
	CXString			SPL;
	int				narg;

	ae2f_ifezerr(h_ctx) return 1;

	unless((aclspv_cxcurkind_t)clang_getCursorKind(c_cur) == CXCursor_CallExpr) {
		err_puts("[aclemit::ray] not a ray terminator call");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	SPL = clang_getCursorSpelling(c_cur);
	p_term = s_term_find((const char*)SPL.data);
	clang_disposeString(SPL);

	unless(p_term) {
		err_puts("[aclemit::ray] not a ray terminator call");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	/** the instruction is declared for the AnyHitKHR stage only: a call in
	 * an entry point that names another model would emit a module the
	 * validator refuses. a plain helper carries no model (MAX) — the
	 * validator's call-graph check decides a helper's stage, not this. */
	if(h_ctx->m_exec_model != (aclspv_wrd_t)SpvExecutionModelMax
			&& h_ctx->m_exec_model != (aclspv_wrd_t)SpvExecutionModelAnyHitKHR) {
		acldiag_reject_cursor_point(h_ctx, c_cur
				, ACLSPV_DIAG_CODE_RAY_TERMINATE_STAGE_INVAL
				, "the ray terminator is for the AnyHitKHR stage only"
				, (aclspv_wrd_t)(sizeof(
					"the ray terminator is for the AnyHitKHR stage only") - 1u));
		return 1;
	}

	/** the instruction's capability and extension: the any-hit entry point
	 * already declared them, a call site states them itself on first use. */
	ae2f_ifezerr(aclctx_add_extension_by_flag_cursor(
				h_ctx, "SPV_KHR_ray_tracing", c_cur))
		return 1;

	ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
				h_ctx, SpvCapabilityRayTracingKHR, c_cur))
		return 1;

	narg = clang_Cursor_getNumArguments(c_cur);

	unless(narg == 0) {
		err_prefix();
		err_call((void), fprintf(stderr
					, "[aclemit::ray] %s takes no argument\n"
					, p_term->m_name));
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	/** a result-less instruction with no operands: [op|1]. never deduplicated:
	 * the instruction is an effect. */
	ae2f_ifezerr(aclcur_cfg_opx_none(p_term->m_op, h_ctx))
		return 1;

	return 0;
}
