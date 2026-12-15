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

#ifndef	aclexpr_visit_opn_coop_h
#define	aclexpr_visit_opn_coop_h

#include <aclutil/scale.h>
#include <util/log.h>
#include <util/visitfromroot.h>

#include <aclexpr.h>
#include <aclexpr/visit/api.h>
#include <aclexpr/op.h>

#include <aclutil/emitx.h>
#include <aclutil/builtin.h>
#include <aclmem.h>

#include <aclutil/builtin.h>

#include <aclattr/matmgr.h>

/** `aclspv_coopload(p [, stride])` and `aclspv_coopstore(p, m [, stride])`.
 *
 * a cooperative matrix is opaque, so it never reaches an interface variable:
 * it is loaded from, and stored to, the element array in a buffer —
 * `OpCooperativeMatrixLoadKHR` / `OpCooperativeMatrixStoreKHR`.
 *
 * the declarations are the user's, marked `__attribute__((overloadable))`, so
 * the stride is either spelled (the buffer's own stride) or left out and
 * derived like an array's.
 * */
ae2f_inline_f static aclexpr_visit_lbl_t aclexpr_visit_opn_coop(
		const CXCursor				c_cur,
		struct aclexpr_visit_data* ae2f_restrict	rdwr_data,
		aclexpr_visit_lbl_t			c_lbl_success,
		aclexpr_visit_lbl_t			c_lbl_fail,
		aclexpr_visit_lbl_t			c_lbl_pass
		) {
	x_scale* ae2f_restrict		NEW_SCALE;
	aclspv_wrd_t* ae2f_restrict	VEC;
	CXString			SPL;
	aclspv_wrd_t			OP = 0;
	aclspv_wrd_t			STRIDE_LIT = 0xFFFFFFFF;
	aclspv_wrd_t			NUM_VAL = 0;
	int				NARG;
	int				I;

	if(c_cur.kind != CXCursor_CallExpr)
		return c_lbl_pass;

	SPL = clang_getCursorSpelling(c_cur);

	/** a builtin is matched by PREFIX: the suffix names the c type, which is
	 * how one lowering serves the several matrix uses. the longer spellings
	 * are tried first so `_fma` cannot be read as a `_coop`-ish name. */
	if(aclutil_is_builtin_prefixed(SPL.data, "aclspv_mat_coop_fma"))
		OP = ACLEXPR_OPN_COOPFMA;
	else if(aclutil_is_builtin_prefixed(SPL.data, "aclspv_mat_coop_len"))
		OP = ACLEXPR_OPN_COOPLEN;
	else if(aclutil_is_builtin_prefixed(SPL.data, "aclspv_coopload")
			|| aclutil_is_builtin_prefixed(SPL.data, "aclspv_mat_coopload"))
		OP = ACLEXPR_OPN_COOPLOAD;
	else if(aclutil_is_builtin_prefixed(SPL.data, "aclspv_coopstore")
			|| aclutil_is_builtin_prefixed(SPL.data, "aclspv_mat_coopstore"))
		OP = ACLEXPR_OPN_COOPSTORE;

	clang_disposeString(SPL);

	unless(OP)
		return c_lbl_pass;

	NARG = clang_Cursor_getNumArguments(c_cur);

	/** load takes the pointer, store the pointer and the matrix; both may
	 * name the stride. */
	ae2f_ifnezerr_strict(
			(OP == ACLEXPR_OPN_COOPFMA && (NARG < 3 || NARG > 4))
			|| (OP != ACLEXPR_OPN_COOPFMA && (NARG < 1 || NARG > 3)))
		return c_lbl_fail;

	{
		/** the stride is a literal, not an expression operand: it is
		 * evaluated here and rides the scale as a NUMBER, so the operand
		 * stream stays the pointer (and the matrix). */
		CXCursor ARG;

		switch(OP) {
			default:
			case ACLEXPR_OPN_COOPLEN:
				NUM_VAL = 1u;
				break;

			case ACLEXPR_OPN_COOPLOAD:
				NUM_VAL = 1u;
				break;

			case ACLEXPR_OPN_COOPSTORE:
				NUM_VAL = 2u;
				break;

			case ACLEXPR_OPN_COOPFMA:
				NUM_VAL = 3u;
				break;
		}

		/** one optional argument: the stride. a length has no storage, so it
		 * takes none. */
		ae2f_ifnezerr_strict((aclspv_wrd_t)NARG != NUM_VAL
				&& ((aclspv_wrd_t)NARG != NUM_VAL + 1
					|| OP == ACLEXPR_OPN_COOPLEN))
			return c_lbl_fail;

		if((aclspv_wrd_t)NARG > NUM_VAL) {
			CXEvalResult EV;

			ARG = clang_Cursor_getArgument(c_cur, (unsigned)NUM_VAL);

			ae2f_ifnezerr_strict(clang_Cursor_isNull(ARG))
				return c_lbl_fail;

			ae2f_ifezerr(EV = clang_Cursor_Evaluate(ARG))
				return c_lbl_fail;

			if(clang_EvalResult_getKind(EV) != CXEval_Int) {
				clang_EvalResult_dispose(EV);
				err_puts("[visit::coop] the stride must be an integer literal");
				_aclctx_err(rdwr_data->m_ctx, ACLSPV_COMPILE_UNHANDLED);
				return c_lbl_fail;
			}

			STRIDE_LIT = (aclspv_wrd_t)clang_EvalResult_getAsInt(EV);
			clang_EvalResult_dispose(EV);
		}
	}

	NEW_SCALE = mk_scale_from_vec(
			&rdwr_data->m_ctx->m_body.m_bootscale
			, (aclspv_wrd_t)(aclutil_count_to_sz(
					ACLEXPR_OPBINCFG_END + NUM_VAL)
				+ (sizeof(aclexpr_opbincfg_extra) * ((size_t)NUM_VAL + 1u)))
			);
	ae2f_ifezerr(NEW_SCALE)
		return c_lbl_fail;

	VEC = get_buf_from_scale2(
			aclspv_wrd_t
			, &rdwr_data->m_ctx->m_body.m_bootscale
			, *NEW_SCALE);

	ae2f_ifezerr(VEC)
		return c_lbl_fail;

	/** only the value operands are cascaded: the pointer (and the matrix). */
	VEC[ACLEXPR_OPBINCFG_NUMOPRND] = NUM_VAL;

	VEC[ACLEXPR_OPBINCFG_OPCODE]	= OP;
	VEC[ACLEXPR_OPBINCFG_RESTYID]	= 0;

	aclmemzero(
			&VEC[ACLEXPR_OPBINCFG_END + NUM_VAL]
			, (aclspv_wrd_t)(sizeof(aclexpr_opbincfg_extra) * ((size_t)NUM_VAL + 1u)));

	/** the meta slot carries what the operands do not: the stride the call
	 * spelled, or 0xFFFFFFFF when it spelled none. it sits after the value
	 * operands' own extras. */
	((aclexpr_opbincfg_extra* ae2f_restrict)(void*)
	 &VEC[ACLEXPR_OPBINCFG_END + NUM_VAL])
		[NUM_VAL].m_literal.m_wrd = STRIDE_LIT;

	/** the literal argument is not cascaded, so the cascade never overwrites
	 * a type slot there: the carve resolves the operand types from the call's
	 * own cursor, which is the only place that still names them. */
	((aclexpr_opbincfg_extra* ae2f_restrict)(void*)
	 &VEC[ACLEXPR_OPBINCFG_END + NUM_VAL])
		[NUM_VAL].m_cursor = c_cur;

	if(OP != ACLEXPR_OPN_COOPSTORE) {
		ae2f_ifezerr(VEC[ACLEXPR_OPBINCFG_RESTYID] = aclty_mk_by_cursor_default2(
					c_cur, rdwr_data->m_ctx))
			return c_lbl_fail;

		/** the storage order is the RESULT matrix type's declaration, and
		 * the call's own cursor is the only place that still names it: the
		 * operand cursors are the pointer and the stride. a load is the only
		 * one that names storage. */
		if(OP == ACLEXPR_OPN_COOPLOAD) {
			VEC[ACLEXPR_OPBINCFG_SPECCONSTANTOP] = (aclspv_wrd_t)
				aclattr_matmgr_row(c_cur, clang_getCursorType(c_cur));
		}
	}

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

	for(I = 0; I < (int)NUM_VAL; ++I) {
		const CXCursor ARG = clang_Cursor_getArgument(c_cur, (unsigned)I);

		ae2f_ifnezerr_strict(clang_Cursor_isNull(ARG))
			return c_lbl_fail;

		(void)aclutil_visitfromroot(ARG, aclexpr_visit, rdwr_data);

		aclctx_err_check(rdwr_data->m_ctx)
			return c_lbl_fail;
	}

	return c_lbl_success;
}

#endif
