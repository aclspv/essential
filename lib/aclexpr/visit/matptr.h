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

/** @file matptr.h
 *
 * the IMPLICIT matrix pointer re-type, which is not accepted.
 *
 * the memory major order is not part of a matrix type, so two matrices that
 * differ only in `aclspv_rowmgr` | `aclspv_colmgr` are one type, and so are
 * their pointers — an implicit conversion between them re-types nothing and
 * would silently reinterpret which declaration's major order applies. it has to
 * be written out as a cast, where the re-type can be checked (see the explicit
 * cast lane).
 *
 * libclang publishes such a conversion as an `UnexposedExpr` that wraps the
 * operand, so that node is where the two declarations are compared.
 * */

#ifndef	aclexpr_visit_matptr_h
#define	aclexpr_visit_matptr_h

#include <aclty.h>
#include <aclattr/matmgr.h>
#include <aclctx/err.h>

typedef struct {
	CXCursor	m_opnd;
	aclspv_bool_t	m_has;
} aclexpr_matptr_opnd_t;

static enum CXChildVisitResult s_aclexpr_matptr_opnd(
		CXCursor			c_cur,
		ae2f_unused CXCursor		c_par,
		CXClientData			rdwr_h
		) {
	aclexpr_matptr_opnd_t* ae2f_restrict H = rdwr_h;

	unless(c_cur.kind == CXCursor_TypeRef) {
		H->m_opnd = c_cur;
		H->m_has = 1;
		return CXChildVisit_Break;
	}

	return CXChildVisit_Continue;
}

/** 1 when `c_cur` is an implicit matrix pointer re-type, which is rejected.
 *
 * the check is: both sides are pointers to one type (the type layer already
 * collapses the two declarations into one), and the two DECLARATIONS disagree
 * about the major order. a cooperative matrix is exempt where the order is a
 * load/store operand — but even there the conversion is only accepted as a
 * cast, so the exemption is the explicit lane's, not this one's.
 * */
ae2f_inline_f static aclspv_bool_t aclexpr_matptr_implicit(
		const CXCursor		c_cur,
		const h_aclspv_ctx_t	h_ctx
		) {
	aclexpr_matptr_opnd_t	O;
	CXType			TY_OUT;
	CXType			TY_IN;
	aclspv_id_t		ID_OUT;
	aclspv_id_t		ID_IN;

	unless(c_cur.kind == CXCursor_UnexposedExpr)
		return 0;

	TY_OUT = clang_getCursorType(c_cur);

	unless(TY_OUT.kind == CXType_Pointer)
		return 0;

	O.m_opnd = clang_getNullCursor();
	O.m_has = 0;

	clang_visitChildren(c_cur, s_aclexpr_matptr_opnd, &O);

	unless(O.m_has)
		return 0;

	TY_IN = clang_getCursorType(O.m_opnd);

	unless(TY_IN.kind == CXType_Pointer)
		return 0;

	/** the two must be one pointer type: anything else is a real
	 * conversion, which is not this lane's business. */
	ae2f_ifezerr(ID_OUT = aclty_mk_by_cursor_default(c_cur, TY_OUT, h_ctx))
		return 0;

	ae2f_ifezerr(ID_IN = aclty_mk_by_cursor_default(O.m_opnd, TY_IN, h_ctx))
		return 0;

	unless(ID_OUT == ID_IN)
		return 0;

	/** one pointer type means one pointee type; only a matrix pointer can
	 * differ in a way that a type does not record. */
	{
		const aclty_t* ae2f_restrict P = aclty_find(ID_OUT, h_ctx);
		aclspv_id_t POI;

		ae2f_ifezerr(P)
			return 0;

		unless(P->m_class == ACLTY_PTR)
			return 0;

		POI = P->m_info.m_ptr.m_type;
		P = aclty_find(POI, h_ctx);

		unless(P && P->m_class == ACLTY_MAT)
			return 0;
	}

	unless(aclattr_matmgr_row(c_cur, TY_OUT)
			!= aclattr_matmgr_row(O.m_opnd, TY_IN))
		return 0;

	err_puts("[visit::matptr] a matrix pointer re-layout must be an explicit cast");
	_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);

	return 1;
}

#endif
