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

#ifndef	aclexpr_carve_elembase_h
#define	aclexpr_carve_elembase_h

#include <aclspv.h>
#include <aclexpr.h>
#include <aclexpr/curreg.h>
#include <aclexpr/util/unwrap.h>
#include <aclexpr/carve/ptr.h>
#include <aclcur/common.h>
#include <aclcur/load/get.h>
#include <aclutil/wrdemit.h>
#include <util/log.h>

/** the first two children of a cursor, for a subscript's (array, index). */
typedef struct {
	CXCursor	m_c[2];
	aclspv_wrd_t	m_n;
} aclexpr_two_t;

static enum CXChildVisitResult aclexpr_two_visit(
		CXCursor		c_cur,
		ae2f_unused CXCursor	c_par,
		CXClientData		rdwr
		) {
	aclexpr_two_t* ae2f_restrict P = rdwr;

	if(P->m_n < 2)
		P->m_c[P->m_n] = c_cur;

	++P->m_n;

	return P->m_n >= 2 ? CXChildVisit_Break : CXChildVisit_Continue;
}

/** the VALUE ID of a subscript's index, for an l-value reached through an
 * array element.
 *
 * a literal folds to a constant; a variable is loaded. anything else is an
 * expression this lane cannot evaluate on its own, so it is refused rather than
 * guessed.
 * */
ae2f_inline_f static aclspv_id_t aclexpr_elem_index_id(
		const CXCursor		c_sub,
		const h_aclspv_ctx_t	h_ctx
		) {
	aclexpr_two_t	TWO;
	CXCursor	IDX;
	CXEvalResult	EV;
	aclspv_id_t	REG;

	TWO.m_c[0] = clang_getNullCursor();
	TWO.m_c[1] = clang_getNullCursor();
	TWO.m_n = 0;

	clang_visitChildren(c_sub, aclexpr_two_visit, &TWO);

	unless(TWO.m_n >= 2)
		return 0;

	IDX = aclexpr_expr_unwrap(TWO.m_c[1]);

	/** a literal folds; a variable is loaded. the KIND decides which, because
	 * evaluating a variable's cursor is not the same question as evaluating a
	 * literal's — clang answers the first with nothing at all. */
	switch((aclspv_cxcurkind_t)clang_getCursorKind(IDX)) {
		case CXCursor_IntegerLiteral:
		case CXCursor_CharacterLiteral:
		case CXCursor_UnaryOperator:
		case CXCursor_BinaryOperator:
			ae2f_ifezerr(EV = clang_Cursor_Evaluate(IDX)) {
				err_puts("[carve1::elembase] the array index could not be folded\n");
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
				return 0;
			}

			unless(clang_EvalResult_getKind(EV) == CXEval_Int) {
				clang_EvalResult_dispose(EV);
				err_puts("[carve1::elembase] the array index is not an integer\n");
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
				return 0;
			}

			{
				const aclspv_id_t R = aclutil_mk_constant_val_id(
						(aclspv_wrd_t)clang_EvalResult_getAsInt(EV), h_ctx);

				clang_EvalResult_dispose(EV);
				return R;
			}

		case CXCursor_DeclRefExpr:
			ae2f_ifezerr(REG = aclexpr_opnd_reg(IDX, h_ctx)) {
				err_puts("[carve1::elembase] the array index names no register\n");
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
				return 0;
			}

			return aclcur_load_reg(REG, h_ctx, 0);

		default:
			err_puts("[carve1::elembase] the array index is neither a literal nor a variable\n");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
			return 0;
	}
}

#endif
