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

/** @file matmgr.h
 *
 * the memory major order of a matrix DECLARATION.
 *
 * the major order is not part of a matrix type: an `OpTypeMatrix` carries no
 * such operand, and a value has no major order at all. it matters only where
 * the matrix meets memory — the declaration's own load and store.
 *
 * column-major is the default, so `aclspv_rowmgr` is the only marker that says
 * anything here.
 * */

#ifndef	aclattr_matmgr_h
#define aclattr_matmgr_h

#include <aclspv.h>
#include <stdio.h>
#include <string.h>

static enum CXChildVisitResult s_aclattr_matmgr_annot(
		CXCursor			c_cur,
		ae2f_unused CXCursor		c_par,
		CXClientData			r_row
		) {
	aclspv_bool_t* ae2f_restrict ROW = r_row;
	CXString	TXT;
	const char*	S;

	unless(c_cur.kind == CXCursor_AnnotateAttr)
		return CXChildVisit_Continue;

	TXT = clang_getCursorSpelling(c_cur);
	S = clang_getCString(TXT);

	if(S && strstr(S, "aclspv_rowmgr")) {
		*ROW = 1;
		clang_disposeString(TXT);
		return CXChildVisit_Break;
	}

	clang_disposeString(TXT);
	return CXChildVisit_Continue;
}

/** scan one type's declarations: the typedef that spells it and the record it
 * resolves to. the marker may sit on either. */
static aclspv_bool_t s_aclattr_matmgr_row_ty(CXType c_ty) {
	aclspv_bool_t ROW = 0;

	clang_visitChildren(
			clang_getTypeDeclaration(c_ty)
			, s_aclattr_matmgr_annot
			, &ROW);

	if(ROW)
		return ROW;

	clang_visitChildren(
			clang_getTypeDeclaration(clang_getCanonicalType(c_ty))
			, s_aclattr_matmgr_annot
			, &ROW);

	return ROW;
}

/** the type a pointer or array declaration stores: its pointee | element, or
 * the type itself when it names the object directly. */
static CXType s_aclattr_matmgr_inner(CXType c_ty) {
	if(c_ty.kind == CXType_Pointer)
		return clang_getPointeeType(c_ty);

	if(c_ty.kind == CXType_ConstantArray || c_ty.kind == CXType_IncompleteArray)
		return clang_getArrayElementType(c_ty);

	return c_ty;
}

/** 1 when the declaration stores its matrix row-major, 0 for column-major.
 *
 * the marker may sit on the declaration, on the typedef that names the type,
 * or on the record the typedef wraps. a POINTER or ARRAY declaration names the
 * matrix it stores indirectly — `f32x4x4_row* p` is a pointer to a row-major
 * matrix — so the pointee is scanned as well: the load through that pointer is
 * where the major order is used.
 * */
static aclspv_bool_t aclattr_matmgr_row(CXCursor c_cur, CXType c_ty) {
	aclspv_bool_t ROW = 0;
	CXType INNER;

	clang_visitChildren(c_cur, s_aclattr_matmgr_annot, &ROW);

	if(ROW)
		return ROW;

	clang_visitChildren(
			clang_getTypeDeclaration(clang_getCursorType(c_cur))
			, s_aclattr_matmgr_annot
			, &ROW);

	if(ROW)
		return ROW;

	if(s_aclattr_matmgr_row_ty(c_ty))
		return 1;

	/** as written first: a pointee spelled through a typedef keeps that
	 * typedef, and the marker sits on it. the canonical form is the second
	 * chance, for a marker on the record itself. */
	INNER = s_aclattr_matmgr_inner(c_ty);

	if(INNER.kind != CXType_Invalid && s_aclattr_matmgr_row_ty(INNER))
		return 1;

	INNER = s_aclattr_matmgr_inner(clang_getCanonicalType(c_ty));

	if(INNER.kind != CXType_Invalid && s_aclattr_matmgr_row_ty(INNER))
		return 1;

	return ROW;
}

#endif
