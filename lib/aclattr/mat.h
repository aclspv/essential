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

/** @file mat.h
 *
 * the TYPE-LEVEL matrix markers of a declaration.
 *
 * a matrix is a struct of one array of a vector, and the marker that makes it
 * one is `aclspv_colmgr` | `aclspv_rowmgr` | `aclspv_mat_coop(scope, use)`.
 *
 * only the cooperative marker changes the SPIR-V type: it is opaque, so it is
 * an `OpTypeCooperativeMatrixKHR` and not an `OpTypeMatrix` at all, and its
 * scope and use are operands OF that type. the other two are markers whose
 * difference is a memory major order, which a TYPE does not carry — the
 * declaration that stores the matrix owns that, read by `matmgr.h`.
 * */

#ifndef	aclattr_mat_h
#define	aclattr_mat_h

#include <aclspv.h>
#include <stdio.h>
#include <string.h>

struct aclattr_mat_marker_t {
	/** some matrix marker is present: the struct is a matrix. */
	aclspv_bool_t	m_any;

	/** `aclspv_mat_coop(scope, use)`: an opaque cooperative matrix. */
	aclspv_bool_t	m_coop;

	/** see enum SpvScope_ (2 workgroup, 3 subgroup). */
	aclspv_wrd_t	m_coop_scope;

	/** see enum SpvCooperativeMatrixUse_ (0 A, 1 B, 2 accumulator). */
	aclspv_wrd_t	m_coop_use;

	/** the operand was written `&id`: it is the SPECIALIZATION CONSTANT id
	 * `id`, not a literal. `#v` and a bare `v` are literals — the same sigils
	 * `aclspv_execmode*` uses. */
	aclspv_bool_t	m_coop_scope_spec;
	aclspv_bool_t	m_coop_use_spec;

	/** the struct's member count. a matrix has exactly one: the columns. */
	aclspv_wrd_t	m_num_field;

	/** that member. */
	CXCursor	m_field;
};

static enum CXChildVisitResult s_aclattr_mat_marker_annot(
		CXCursor			c_cur,
		ae2f_unused CXCursor		c_par,
		CXClientData			r_marker
		) {
	struct aclattr_mat_marker_t* ae2f_restrict M = r_marker;
	CXString	TXT;
	const char*	S;

	unless(c_cur.kind == CXCursor_AnnotateAttr)
		return CXChildVisit_Continue;

	TXT = clang_getCursorSpelling(c_cur);
	S = clang_getCString(TXT);

	/** the cooperative marker is matched WITH its parenthesis: other markers
	 * share the prefix — `aclspv_mat_coop_transpose` decorates a conversion,
	 * not a type — and reading one as the other would build a matrix type with
	 * a zero scope and use. */
	unless(S) {
		clang_disposeString(TXT);
		return CXChildVisit_Continue;
	}

	{
		const char* const COOP = strstr(S, "aclspv_mat_coop(");

		if(COOP || strstr(S, "aclspv_rowmgr") || strstr(S, "aclspv_colmgr")) {
			M->m_any = 1;
		}

		if(COOP) {
			const char* ARGS = strchr(S, '(');

			M->m_coop = 1;

			if(ARGS) {
				const char* P = ARGS + 1;
				aclspv_wrd_t V[2];
				aclspv_bool_t SPEC[2];
				unsigned I;

				for(I = 0; I < 2; ++I) {
					SPEC[I] = 0;

					while(*P == ' ') ++P;

					if(*P == '&') {
						SPEC[I] = 1;
						++P;
					} else if(*P == '#') {
						++P;
					}

					{
						unsigned long N = 0;

						if(sscanf(P, "%lu", &N) != 1)
							break;

						V[I] = (aclspv_wrd_t)N;
					}

					/** step over the number and the separator. */
					while(*P >= '0' && *P <= '9') ++P;
					while(*P == ' ') ++P;

					if(*P == ',') ++P;
				}

				if(I == 2) {
					M->m_coop_scope		= V[0];
					M->m_coop_use		= V[1];
					M->m_coop_scope_spec	= SPEC[0];
					M->m_coop_use_spec	= SPEC[1];
				}
			}
		}
	}

	clang_disposeString(TXT);
	return CXChildVisit_Continue;
}

static enum CXChildVisitResult s_aclattr_mat_marker_field(
		CXCursor			c_cur,
		ae2f_unused CXCursor		c_par,
		CXClientData			r_marker
		) {
	struct aclattr_mat_marker_t* ae2f_restrict M = r_marker;

	unless(c_cur.kind == CXCursor_FieldDecl)
		return CXChildVisit_Continue;

	if(!M->m_num_field)
		M->m_field = c_cur;

	++M->m_num_field;
	return CXChildVisit_Continue;
}

/** read the type-level matrix markers of a declaration.
 *
 * the markers may sit on the declaration, on the typedef that names the type,
 * or on the record the typedef wraps — `typedef __attribute__((...)) struct {
 * ... } name;` attaches them to the record, not to the typedef. the members
 * come from the record alone: the typedef lists the same fields, so scanning
 * both would count every member twice.
 * */
/** the type a pointer or array names behind it: its pointee | element, or the
 * type itself. the pointee is taken AS WRITTEN, so a typedef that carries the
 * markers is not lost to canonicalisation. */
static CXType s_aclattr_mat_inner(CXType c_ty) {
	if(c_ty.kind == CXType_Pointer)
		return clang_getPointeeType(c_ty);

	if(c_ty.kind == CXType_ConstantArray || c_ty.kind == CXType_IncompleteArray)
		return clang_getArrayElementType(c_ty);

	return c_ty;
}

/** scan one type's declarations: as written and canonical, and the type behind
 * a pointer | array. */
static struct aclattr_mat_marker_t* s_aclattr_mat_scan_ty(
		CXType					c_ty,
		struct aclattr_mat_marker_t* ae2f_restrict	M
		) {
	const CXType INNER	= s_aclattr_mat_inner(c_ty);
	const CXType INNER_C	= clang_getCanonicalType(INNER);

	clang_visitChildren(clang_getTypeDeclaration(c_ty), s_aclattr_mat_marker_annot, M);
	clang_visitChildren(clang_getTypeDeclaration(clang_getCanonicalType(c_ty)), s_aclattr_mat_marker_annot, M);
	clang_visitChildren(clang_getTypeDeclaration(INNER), s_aclattr_mat_marker_annot, M);
	clang_visitChildren(clang_getTypeDeclaration(INNER_C), s_aclattr_mat_marker_annot, M);

	return M;
}

static struct aclattr_mat_marker_t aclattr_get_mat_marker(CXCursor c_cur, CXType c_ty) {
	struct aclattr_mat_marker_t M;

	memset(&M, 0, sizeof(M));
	M.m_field = clang_getNullCursor();

	clang_visitChildren(c_cur, s_aclattr_mat_marker_annot, &M);
	clang_visitChildren(
			clang_getTypeDeclaration(clang_getCursorType(c_cur))
			, s_aclattr_mat_marker_annot
			, &M);

	(void)s_aclattr_mat_scan_ty(c_ty, &M);
	(void)s_aclattr_mat_scan_ty(clang_getCursorType(c_cur), &M);

	clang_visitChildren(
			clang_getTypeDeclaration(clang_getCanonicalType(s_aclattr_mat_inner(c_ty)))
			, s_aclattr_mat_marker_field
			, &M);

	return M;
}

#endif
