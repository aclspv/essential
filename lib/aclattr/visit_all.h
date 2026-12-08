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

#ifndef	aclattr_visit_all_h
#define aclattr_visit_all_h

#include <acldef.h>
#include <clang-c/Index.h>

/** @file visit_all.h
 *
 * one traversal for every marker read.
 *
 * an annotation may sit on the USE SITE, on the typedef that names its type,
 * on the record that typedef wraps, or on a typedef one layer down — a shader
 * is free to wrap a marked typedef again (`typedef __sampler_t my_smp;`). every
 * reader would otherwise re-invent the same ladder of `clang_visitChildren`
 * calls, and each re-invention misses a rung.
 *
 * `aclattr_visit_all` runs ONE visitor over every cursor a marker can hide on:
 *
 *  - the cursor itself, its canonical cursor, the declaration of its type, and
 *    the declaration of its canonical type;
 *  - each of those followed down its TYPEDEF CHAIN;
 *  - and, one step behind a pointer or an array, what that names.
 *
 * the visitor is the ordinary libclang one, so `CXChildVisit_Break` stops a
 * walk early exactly as it does there.
 * */

/** walk the typedef chain from `c_cur`, calling `c_visitor` on each link.
 *
 * the walk ENDS on the cursor kind: a typedef's underlying type either names
 * another typedef/alias (keep going) or it does not (stop). C forbids a typedef
 * cycle, so there is nothing to bound — and a chain cannot spin, since each
 * step is the declaration of a strictly inner type.
 * */
static void aclattr_visit_chain(
		CXCursor		c_cur,
		CXCursorVisitor		c_visitor,
		CXClientData		r_data
		) {
	CXCursor	CUR = c_cur;

	while(clang_getCursorKind(CUR) == CXCursor_TypedefDecl
			|| clang_getCursorKind(CUR) == CXCursor_TypeAliasDecl) {
		CXType		UNDER;
		CXCursor	NEXT;

		clang_visitChildren(CUR, c_visitor, r_data);

		UNDER	= clang_getTypedefDeclUnderlyingType(CUR);
		NEXT	= clang_getTypeDeclaration(UNDER);

		unless(clang_getCursorKind(NEXT) == CXCursor_TypedefDecl
				|| clang_getCursorKind(NEXT) == CXCursor_TypeAliasDecl)
			return;

		CUR = NEXT;
	}

	/** the innermost cursor is not a typedef: it may carry the marker itself
	 * (a record declaration, a struct field, a parameter). */
	clang_visitChildren(CUR, c_visitor, r_data);
}

/** run `c_visitor` over every cursor the use site (`c_cur`, `c_ty`) reaches.
 * */
static void aclattr_visit_all(
		CXCursor		c_cur,
		CXType			c_ty,
		CXCursorVisitor		c_visitor,
		CXClientData		r_data
		) {
	const CXCursor	CANON_CUR	= clang_getCanonicalCursor(c_cur);
	const CXCursor	TYPE_CUR	= clang_getTypeDeclaration(c_ty);
	const CXCursor	TYPE_CANON	= clang_getTypeDeclaration(
						clang_getCanonicalType(c_ty));
	CXCursor	BEHIND;

	aclattr_visit_chain(c_cur, c_visitor, r_data);
	aclattr_visit_chain(CANON_CUR, c_visitor, r_data);
	aclattr_visit_chain(TYPE_CUR, c_visitor, r_data);
	aclattr_visit_chain(TYPE_CANON, c_visitor, r_data);

	switch((aclspv_cxtykind_t)c_ty.kind) {
		case CXType_Pointer:
			BEHIND = clang_getTypeDeclaration(
					clang_getPointeeType(c_ty));
			break;

		case CXType_ConstantArray:
		case CXType_IncompleteArray:
			BEHIND = clang_getTypeDeclaration(
					clang_getArrayElementType(c_ty));
			break;

		default:
			return;
	}

	aclattr_visit_chain(BEHIND, c_visitor, r_data);
}

#endif
