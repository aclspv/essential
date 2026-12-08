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

/** @file img.h
 *
 * the TYPE-LEVEL image markers:
 *
 *   aclspv_img(dim, depth, arrayed, ms, sampled, format, access)
 *   aclspv_sampler
 *   aclspv_sampled_img
 *
 * an image is a struct of one multidimensional array of the sampled type: the
 * rank is the coordinate arity and the extents are ignored. a sampler is the
 * nbar-style void-pointer handle. a sampled image is a struct of one image
 * type.
 * */

#ifndef	aclattr_img_h
#define	aclattr_img_h

#include <aclspv.h>
#include <string.h>
#include <aclscan/scan.h>

/** the optional access qualifier is omitted by this value. */
#define	ACLATTR_IMG_ACCESS_NONE	((aclspv_wrd_t)0xFFFFFFFFu)

struct aclattr_img_marker_t {
	h_aclspv_ctx_t	m_ctx;
	CXCursor	m_cur;

	/** an `aclspv_img(...)` marker is present. */
	aclspv_bool_t	m_any;

	/** the marker was present but its argument list was not seven words. */
	aclspv_bool_t	m_malformed;

	aclspv_wrd_t	m_dim;
	aclspv_wrd_t	m_depth;
	aclspv_wrd_t	m_arrayed;
	aclspv_wrd_t	m_ms;
	aclspv_wrd_t	m_sampled;
	aclspv_wrd_t	m_format;
	aclspv_wrd_t	m_access;
};

struct s_aclattr_text_scan_t {
	const char*	m_needle;
	aclspv_bool_t	m_hit;
};


static enum CXChildVisitResult s_aclattr_img_annot(
		CXCursor			c_cur,
		ae2f_unused CXCursor		c_par,
		CXClientData			r_marker
		) {
	struct aclattr_img_marker_t* ae2f_restrict M = r_marker;
	CXString	TXT;
	const char*	S;
	aclspv_wrd_t	V[7];

	unless(c_cur.kind == CXCursor_AnnotateAttr)
		return CXChildVisit_Recurse;

	TXT = clang_getCursorSpelling(c_cur);
	S = clang_getCString(TXT);

	if(!S) {
		clang_disposeString(TXT);
		return CXChildVisit_Continue;
	}

	if(aclscan_tag_u32x7_at(M->m_ctx, c_cur, S, (aclspv_wrd_t)strlen(S)
			, "aclspv_img"
			, (aclspv_wrd_t)(sizeof("aclspv_img") - 1u)
			, V)) {
		clang_disposeString(TXT);
		return CXChildVisit_Continue;
	}

	M->m_any = 1;
	M->m_cur = c_cur;
	M->m_dim = V[0];
	M->m_depth = V[1];
	M->m_arrayed = V[2];
	M->m_ms = V[3];
	M->m_sampled = V[4];
	M->m_format = V[5];
	M->m_access = V[6];

	clang_disposeString(TXT);
	return CXChildVisit_Break;
}

static enum CXChildVisitResult s_aclattr_text_annot(
		CXCursor			c_cur,
		ae2f_unused CXCursor		c_par,
		CXClientData			r_scan
		) {
	struct s_aclattr_text_scan_t* ae2f_restrict S = r_scan;
	CXString	TXT;
	const char*	T;

	unless(c_cur.kind == CXCursor_AnnotateAttr)
		return CXChildVisit_Recurse;

	TXT = clang_getCursorSpelling(c_cur);
	T = clang_getCString(TXT);

	if(T && strstr(T, S->m_needle))
		S->m_hit = 1;

	clang_disposeString(TXT);
	return S->m_hit ? CXChildVisit_Break : CXChildVisit_Continue;
}

/** scan a cursor and the TYPEDEF CHAIN behind it.
 *
 * a marker may sit on the typedef that names a type, and a shader may wrap
 * that typedef again (`typedef __sampler_t my_sampler;`). the use site then
 * names only the wrapper, so walking the chain is what lets a double typedef
 * keep the marker the inner one carries.
 *
 * the walk ENDS on the cursor kind: a typedef's underlying type either names
 * another typedef/alias (keep going) or it does not (stop). C forbids a typedef
 * cycle, so there is nothing to bound — and a chain cannot spin, since each
 * step is the declaration of a strictly inner type.
 * */
static void s_aclattr_scan_chain(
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

		/** the underlying type names no declaration: it is a builtin, and the
		 * chain stops here. the nested kind test in the loop condition is what
		 * keeps this from spinning. */
		unless(clang_getCursorKind(NEXT) == CXCursor_TypedefDecl
				|| clang_getCursorKind(NEXT) == CXCursor_TypeAliasDecl)
			return;

		CUR = NEXT;
	}

	/** the innermost cursor is not a typedef: scan what it carries (a record
	 * declaration holds the marker on a field or on itself). */
	clang_visitChildren(CUR, c_visitor, r_data);
}

/** scan the declaration, its canonical cursor, the type declaration and the
 * canonical type declaration: a marker may sit on the typedef or on the record
 * the typedef wraps. each of those is scanned through its TYPEDEF CHAIN, so a
 * marker one layer down still reaches the use site. */
static void s_aclattr_scan_all(
		CXCursor		c_cur,
		CXType			c_ty,
		CXCursorVisitor		c_visitor,
		CXClientData		r_data
		) {
	const CXCursor	CANON_CUR	= clang_getCanonicalCursor(c_cur);
	const CXCursor	TYPE_CUR	= clang_getTypeDeclaration(c_ty);
	const CXCursor	TYPE_CANON	= clang_getTypeDeclaration(
						clang_getCanonicalType(c_ty));
	CXCursor	TYPEDEF;

	s_aclattr_scan_chain(c_cur, c_visitor, r_data);
	s_aclattr_scan_chain(CANON_CUR, c_visitor, r_data);
	s_aclattr_scan_chain(TYPE_CUR, c_visitor, r_data);
	s_aclattr_scan_chain(TYPE_CANON, c_visitor, r_data);

	/** and behind a pointer or an array at what it names — the same reach
	 * `aclattr_is_nbar` already takes. */
	TYPEDEF = c_ty.kind == CXType_Pointer
			? clang_getTypeDeclaration(clang_getPointeeType(c_ty))
			: c_ty.kind == CXType_ConstantArray
				|| c_ty.kind == CXType_IncompleteArray
			? clang_getTypeDeclaration(clang_getArrayElementType(c_ty))
			: clang_getNullCursor();

	s_aclattr_scan_chain(TYPEDEF, c_visitor, r_data);
}

ae2f_unused static struct aclattr_img_marker_t aclattr_get_img_marker(
		CXCursor		c_cur,
		CXType			c_ty,
		const h_aclspv_ctx_t	h_ctx
		) {
	struct aclattr_img_marker_t M;

	memset(&M, 0, sizeof(M));
	M.m_ctx = h_ctx;

	(void)s_aclattr_scan_all(
			c_cur, c_ty
			, s_aclattr_img_annot
			, &M);

	return M;
}

ae2f_unused static aclspv_bool_t aclattr_is_sampler(CXCursor c_cur, CXType c_ty) {
	struct s_aclattr_text_scan_t S;

	S.m_needle	= "aclspv_sampler";
	S.m_hit		= 0;

	(void)s_aclattr_scan_all(c_cur, c_ty, s_aclattr_text_annot, &S);

	return S.m_hit;
}

ae2f_unused static aclspv_bool_t aclattr_is_sampled_img(CXCursor c_cur, CXType c_ty) {
	struct s_aclattr_text_scan_t S;

	S.m_needle	= "aclspv_sampled_img";
	S.m_hit		= 0;

	(void)s_aclattr_scan_all(c_cur, c_ty, s_aclattr_text_annot, &S);

	return S.m_hit;
}

/** the INTEL VME marker is a VENDOR one: with `ACLSPV_SUPPORT_INTEL` off the
 * marker is not looked for, so an `aclspv_vme_img` annotation is an ordinary
 * comment that wraps nothing. */
#if	__ACLSPV_SUPPORT_INTEL
ae2f_unused static aclspv_bool_t aclattr_is_vme_img(CXCursor c_cur, CXType c_ty) {
	struct s_aclattr_text_scan_t S;

	S.m_needle	= "aclspv_vme_img";
	S.m_hit		= 0;

	(void)s_aclattr_scan_all(c_cur, c_ty, s_aclattr_text_annot, &S);

	return S.m_hit;
}
#else
ae2f_unused static aclspv_bool_t aclattr_is_vme_img(
		ae2f_unused CXCursor	c_cur,
		ae2f_unused CXType		c_ty
		) {
	return 0;
}
#endif

#endif

struct aclattr_untyped_ptr_marker_t {
	h_aclspv_ctx_t	m_ctx;
	aclspv_bool_t	m_any;
	aclspv_bool_t	m_malformed;
	aclspv_wrd_t	m_storage;
};

ae2f_unused static enum CXChildVisitResult s_aclattr_untyped_ptr_annot(
		CXCursor			c_cur,
		ae2f_unused CXCursor		c_par,
		CXClientData			r_marker
		) {
	struct aclattr_untyped_ptr_marker_t* ae2f_restrict M = r_marker;
	CXString	TXT;
	const char*	S;
	unsigned	V = 0;

	unless(c_cur.kind == CXCursor_AnnotateAttr)
		return CXChildVisit_Recurse;

	TXT = clang_getCursorSpelling(c_cur);
	S = clang_getCString(TXT);

	if(!S) {
		clang_disposeString(TXT);
		return CXChildVisit_Continue;
	}

	if(aclscan_tag_u32_at(M->m_ctx, c_cur, S, (aclspv_wrd_t)strlen(S)
			, "aclspv_untyped_ptr"
			, (aclspv_wrd_t)(sizeof("aclspv_untyped_ptr") - 1u)
			, (aclspv_wrd_t*)&V)) {
		clang_disposeString(TXT);
		return CXChildVisit_Continue;
	}

	M->m_any = 1;
	M->m_storage = (aclspv_wrd_t)V;
	clang_disposeString(TXT);
	return CXChildVisit_Break;
}

ae2f_unused static struct aclattr_untyped_ptr_marker_t
aclattr_get_untyped_ptr(
		CXCursor		c_cur,
		CXType			c_ty,
		const h_aclspv_ctx_t	h_ctx
		) {
	struct aclattr_untyped_ptr_marker_t M;

	memset(&M, 0, sizeof(M));
	M.m_ctx = h_ctx;

	(void)s_aclattr_scan_all(
			c_cur, c_ty
			, s_aclattr_untyped_ptr_annot
			, &M);

	return M;
}
