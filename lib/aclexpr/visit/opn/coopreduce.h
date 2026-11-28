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

#ifndef	aclexpr_visit_opn_coopreduce_h
#define	aclexpr_visit_opn_coopreduce_h

#include <aclutil/scale.h>
#include <util/log.h>

#include <aclexpr.h>
#include <aclexpr/visit/api.h>
#include <aclexpr/op.h>

#include <aclutil/emitx.h>
#include <aclutil/builtin.h>
#include <util/visitfromroot.h>

#include <aclmem.h>

/** `aclspv_mat_coop_reduce(m, mode, combine)`.
 *
 * `OpCooperativeMatrixReduceEXT`: each element of the result is a row, a
 * column, or a 2x2 neighbourhood of the source combined by `combine`.
 *
 * `mode` is the `Reduce` mask — `1` row, `2` column, `4` 2x2, and `1 | 2` for
 * the whole matrix. it is a LITERAL of the instruction, not an operand, so it
 * is evaluated here and rides the scale as a number.
 *
 * `combine` names a function — the instruction takes an `OpFunction` id, not a
 * value. the argument is not cascaded as a value for the same reason; the
 * carve resolves it, and the body scheduler counts the reference as a use.
 * */
ae2f_inline_f static aclexpr_visit_lbl_t aclexpr_visit_opn_coopreduce(
		const CXCursor				c_cur,
		struct aclexpr_visit_data* ae2f_restrict	rdwr_data,
		aclexpr_visit_lbl_t			c_lbl_success,
		aclexpr_visit_lbl_t			c_lbl_fail,
		aclexpr_visit_lbl_t			c_lbl_pass
		) {
	x_scale* ae2f_restrict		NEW_SCALE;
	aclspv_wrd_t* ae2f_restrict	VEC;
	CXString			SPL;
	CXCursor			ARG_MAT;
	CXCursor			ARG_MODE;
	CXEvalResult			EV;
	aclspv_wrd_t			MODE = 0;

	if(c_cur.kind != CXCursor_CallExpr)
		return c_lbl_pass;

	SPL = clang_getCursorSpelling(c_cur);

	unless(aclutil_is_builtin_prefixed(SPL.data, "aclspv_mat_coop_reduce")) {
		clang_disposeString(SPL);
		return c_lbl_pass;
	}

	clang_disposeString(SPL);

	ae2f_ifnezerr_strict(clang_Cursor_getNumArguments(c_cur) != 3)
		return c_lbl_fail;

	/** the mode is an immediate: evaluate it without cascading. */
	ARG_MODE = clang_Cursor_getArgument(c_cur, 1);
	ae2f_ifnezerr_strict(clang_Cursor_isNull(ARG_MODE))
		return c_lbl_fail;

	ae2f_ifezerr(EV = clang_Cursor_Evaluate(ARG_MODE))
		return c_lbl_fail;

	if(clang_EvalResult_getKind(EV) != CXEval_Int) {
		clang_EvalResult_dispose(EV);
		err_puts("[visit::coopreduce] the reduce mode must be an integer literal");
		_aclctx_err(rdwr_data->m_ctx, ACLSPV_COMPILE_UNHANDLED);
		return c_lbl_fail;
	}

	MODE = (aclspv_wrd_t)clang_EvalResult_getAsInt(EV);
	clang_EvalResult_dispose(EV);

	NEW_SCALE = mk_scale_from_vec(
			&rdwr_data->m_ctx->m_body.m_bootscale
			, aclutil_count_to_sz(ACLEXPR_OPBINCFG_END + 1)
			+ (sizeof(aclexpr_opbincfg_extra) << 1)
			);
	ae2f_ifezerr(NEW_SCALE)
		return c_lbl_fail;

	VEC = get_buf_from_scale2(
			aclspv_wrd_t
			, &rdwr_data->m_ctx->m_body.m_bootscale
			, *NEW_SCALE);

	ae2f_ifezerr(VEC)
		return c_lbl_fail;

	VEC[ACLEXPR_OPBINCFG_NUMOPRND]	= 1;
	VEC[ACLEXPR_OPBINCFG_OPCODE]	= ACLEXPR_OPN_COOPREDUCE;

	aclmemzero(&VEC[ACLEXPR_OPBINCFG_END + 1], sizeof(aclexpr_opbincfg_extra) << 1);

	/** the reduce mask and the combiner ride the extras: they are what the
	 * operands do not carry. the combiner names a function, so its cursor is
	 * kept for the carve to resolve. */
	((aclexpr_opbincfg_extra* ae2f_restrict)(void*)
	 &VEC[ACLEXPR_OPBINCFG_END + 1])
		[1].m_literal.m_wrd = MODE;

	((aclexpr_opbincfg_extra* ae2f_restrict)(void*)
	 &VEC[ACLEXPR_OPBINCFG_END + 1])
		[1].m_cursor = clang_Cursor_getArgument(c_cur, 2);

	ae2f_ifezerr(VEC[ACLEXPR_OPBINCFG_RESTYID] = aclty_mk_by_cursor_default2(
				c_cur
				, rdwr_data->m_ctx))
		return c_lbl_fail;

	ae2f_ifnezerr_strict(s_aclmem_cgrow2(
				&rdwr_data->m_ctx->m_body.m_cmdcountstck
				, rdwr_data->m_num_cmdcounter + 1
				, sizeof(aclexpr_cmdcounterstckelm)
				, ACLSPV_COMPILE_ALLOC_FAILED_EXPR))
		return c_lbl_fail;

	(void)++rdwr_data->m_num_cmdcounter;
	((aclexpr_cmdcounterstckelm* ae2f_restrict)
	 rdwr_data->m_ctx->m_body.m_cmdcountstck.m_p)
		[rdwr_data->m_num_cmdcounter - 1].m_count_oprnd = 0;

	ARG_MAT = clang_Cursor_getArgument(c_cur, 0);
	ae2f_ifnezerr_strict(clang_Cursor_isNull(ARG_MAT))
		return c_lbl_fail;

	(void)aclutil_visitfromroot(ARG_MAT, aclexpr_visit, rdwr_data);

	aclctx_err_check(rdwr_data->m_ctx)
		return c_lbl_fail;

	return c_lbl_success;
}

#endif
