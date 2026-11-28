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

#ifndef	aclexpr_visit_op2_matmul_h
#define aclexpr_visit_op2_matmul_h

#include <aclutil/scale.h>
#include <util/log.h>

#include <aclexpr.h>
#include <aclexpr/visit/api.h>
#include <aclexpr/op.h>

#include <aclutil/emitx.h>
#include <aclutil/builtin.h>
#include <util/visitfromroot.h>

#include <aclmem.h>

/** `aclspv_matmul`.
 *
 * one spelling for every matrix product; the carve picks the SPIR-V opcode
 * from the operand types:
 *
 *   matrix * matrix -> matrix   (OpMatrixTimesMatrix)
 *   matrix * vector -> vector   (OpMatrixTimesVector)
 *   vector * matrix -> vector   (OpVectorTimesMatrix)
 *
 * the declarations are the user's, marked `__attribute__((overloadable))`
 * so one name carries every signature the matrix types need.
 *
 * a call has the callee as its first child and the two arguments as the
 * next two. the callee must not enter the expression operand stream, so both
 * arguments are visited here and the scale is carved once they are in.
 * */
ae2f_inline_f static aclexpr_visit_lbl_t aclexpr_visit_op2_matmul(
		const CXCursor				c_cur,
		struct aclexpr_visit_data* ae2f_restrict	rdwr_data,
		aclexpr_visit_lbl_t			c_lbl_success,
		aclexpr_visit_lbl_t			c_lbl_fail,
		aclexpr_visit_lbl_t			c_lbl_pass
		) {
	x_scale* ae2f_restrict		NEW_SCALE;
	aclspv_wrd_t* ae2f_restrict	VEC;
	CXString			SPL;
	CXCursor			ARG0;
	CXCursor			ARG1;

	if(c_cur.kind != CXCursor_CallExpr)
		return c_lbl_pass;

	SPL = clang_getCursorSpelling(c_cur);

	unless(aclutil_is_builtin_prefixed(SPL.data, "aclspv_matmul")) {
		clang_disposeString(SPL);
		return c_lbl_pass;
	}

	clang_disposeString(SPL);

	ae2f_ifnezerr_strict(clang_Cursor_getNumArguments(c_cur) != 2)
		return c_lbl_fail;

	NEW_SCALE = mk_scale_from_vec(
			&rdwr_data->m_ctx->m_body.m_bootscale
			, aclutil_count_to_sz(ACLEXPR_OPBINCFG_END + 2)
			+ (sizeof(aclexpr_opbincfg_extra) * 2)
			);
	ae2f_ifezerr(NEW_SCALE)
		return c_lbl_fail;

	VEC = get_buf_from_scale2(
			aclspv_wrd_t
			, &rdwr_data->m_ctx->m_body.m_bootscale
			, *NEW_SCALE);

	ae2f_ifezerr(VEC)
		return c_lbl_fail;

	VEC[ACLEXPR_OPBINCFG_NUMOPRND]	= 2;
	VEC[ACLEXPR_OPBINCFG_OPCODE]	= ACLEXPR_OP2_MATMUL;
	VEC[ACLEXPR_OPBINCFG_RESTYID]	= 0;

	aclmemzero(&VEC[ACLEXPR_OPBINCFG_END + 2], sizeof(aclexpr_opbincfg_extra) << 1);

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

	ARG0 = clang_Cursor_getArgument(c_cur, 0);
	ae2f_ifnezerr_strict(clang_Cursor_isNull(ARG0))
		return c_lbl_fail;

	(void)aclutil_visitfromroot(ARG0, aclexpr_visit, rdwr_data);

	aclctx_err_check(rdwr_data->m_ctx)
		return c_lbl_fail;

	ARG1 = clang_Cursor_getArgument(c_cur, 1);
	ae2f_ifnezerr_strict(clang_Cursor_isNull(ARG1))
		return c_lbl_fail;

	(void)aclutil_visitfromroot(ARG1, aclexpr_visit, rdwr_data);

	aclctx_err_check(rdwr_data->m_ctx)
		return c_lbl_fail;

	return c_lbl_success;
}

#endif
