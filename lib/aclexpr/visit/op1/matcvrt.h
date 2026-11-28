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

#ifndef	aclexpr_visit_op1_matcvrt_h
#define	aclexpr_visit_op1_matcvrt_h

#include "../../op.h"
#include "../api.h"

#include <aclutil/scale.h>
#include <util/visitfromroot.h>
#include <aclutil/wrdemit.h>

#include <aclattr/cooptrans.h>

#include <aclty.h>
#include <aclmem.h>

/** `aclspv_matcvrt(m)`.
 *
 * a matrix c type is a user struct, so two different c types can name one
 * SPIR-V matrix type — a renamed column member, a different layout annotation,
 * a separate typedef. this call re-types a matrix expression from one such c
 * type to another; the value is unchanged, so it emits no instruction.
 *
 * the result type is the call's own type, which the user's
 * `__attribute__((overloadable))` declaration fixes. two matrices that differ
 * in SPIR-V are not convertible and are a hard error.
 * */
ae2f_inline_f static aclexpr_visit_lbl_t aclexpr_visit_op1_matcvrt(
		const CXCursor				c_cur,
		struct aclexpr_visit_data* ae2f_restrict	rdwr_data,
		aclexpr_visit_lbl_t			c_lbl_success,
		aclexpr_visit_lbl_t			c_lbl_fail,
		aclexpr_visit_lbl_t			c_lbl_pass
		) {
	x_scale* ae2f_restrict		NEW_SCALE;
	aclspv_wrd_t* ae2f_restrict	VEC;
	CXString			SPL;
	CXCursor			ARG;

	if(c_cur.kind != CXCursor_CallExpr)
		return c_lbl_pass;

	SPL = clang_getCursorSpelling(c_cur);

	unless(aclutil_is_builtin_prefixed(SPL.data, "aclspv_matcvrt")) {
		clang_disposeString(SPL);
		return c_lbl_pass;
	}

	clang_disposeString(SPL);

	ae2f_ifnezerr_strict(clang_Cursor_getNumArguments(c_cur) != 1)
		return c_lbl_fail;

	NEW_SCALE = mk_scale_from_vec(
			&rdwr_data->m_ctx->m_body.m_bootscale
			, aclutil_count_to_sz(ACLEXPR_OPBINCFG_END + 1)
			+ sizeof(aclexpr_opbincfg_extra)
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
	VEC[ACLEXPR_OPBINCFG_OPCODE]	= ACLEXPR_OP1_MATCVRT;

	aclmemzero(&VEC[ACLEXPR_OPBINCFG_END + 1], sizeof(aclexpr_opbincfg_extra));

	/** `SPV_EXT_cooperative_matrix_maintenance1` decorates the CONVERSION
	 * with the transpose, not the type, so the flag is read from the callee's
	 * declaration and rides the scale. */
	VEC[ACLEXPR_OPBINCFG_SPECCONSTANTOP]
		= (aclspv_wrd_t)aclattr_mat_coop_transpose(c_cur);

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
				, ACLSPV_COMPILE_ALLOC_FAILED_EXPR))
		return c_lbl_fail;

	(void)++rdwr_data->m_num_cmdcounter;
	((aclexpr_cmdcounterstckelm* ae2f_restrict)
	 rdwr_data->m_ctx->m_body.m_cmdcountstck.m_p)
		[rdwr_data->m_num_cmdcounter - 1].m_count_oprnd = 0;

	ARG = clang_Cursor_getArgument(c_cur, 0);
	ae2f_ifnezerr_strict(clang_Cursor_isNull(ARG))
		return c_lbl_fail;

	(void)aclutil_visitfromroot(ARG, aclexpr_visit, rdwr_data);

	aclctx_err_check(rdwr_data->m_ctx)
		return c_lbl_fail;

	return c_lbl_success;
}

#endif
