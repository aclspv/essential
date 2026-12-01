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
#include <stdio.h>
#include <string.h>

/** the optional access qualifier is omitted by this value. */
#define	ACLATTR_IMG_ACCESS_NONE	((aclspv_wrd_t)0xFFFFFFFFu)

struct aclattr_img_marker_t {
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

/** find `aclspv_img` followed by an opening parenthesis. this is what keeps
 * the builtin prefix `aclspv_img_*` from being read as a type marker. */
static const char* s_aclattr_img_needle(const char* c_s) {
	const char* P = c_s;

	while((P = strstr(P, "aclspv_img"))) {
		const char* Q = P + 10;

		while(*Q == ' ' || *Q == '\t')
			++Q;

		if(*Q == '(')
			return P;

		P += 10;
	}

	return 0;
}

static enum CXChildVisitResult s_aclattr_img_annot(
		CXCursor			c_cur,
		ae2f_unused CXCursor		c_par,
		CXClientData			r_marker
		) {
	struct aclattr_img_marker_t* ae2f_restrict M = r_marker;
	CXString	TXT;
	const char*	S;
	const char*	NEEDLE;
	unsigned	V[7];
	int		N;

	unless(c_cur.kind == CXCursor_AnnotateAttr)
		return CXChildVisit_Recurse;

	TXT = clang_getCursorSpelling(c_cur);
	S = clang_getCString(TXT);

	if(!S) {
		clang_disposeString(TXT);
		return CXChildVisit_Continue;
	}

	NEEDLE = s_aclattr_img_needle(S);

	if(!NEEDLE) {
		clang_disposeString(TXT);
		return CXChildVisit_Continue;
	}

	N = sscanf(NEEDLE
			, "aclspv_img ( %u , %u , %u , %u , %u , %u , %u )"
			, &V[0], &V[1], &V[2], &V[3]
			, &V[4], &V[5], &V[6]);

	M->m_any = 1;

	if(N != 7) {
		M->m_malformed = 1;
		clang_disposeString(TXT);
		return CXChildVisit_Break;
	}

	M->m_dim	= (aclspv_wrd_t)V[0];
	M->m_depth	= (aclspv_wrd_t)V[1];
	M->m_arrayed	= (aclspv_wrd_t)V[2];
	M->m_ms		= (aclspv_wrd_t)V[3];
	M->m_sampled	= (aclspv_wrd_t)V[4];
	M->m_format	= (aclspv_wrd_t)V[5];
	M->m_access	= (aclspv_wrd_t)V[6];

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

/** scan the declaration, its canonical cursor, the type declaration and the
 * canonical type declaration: a marker may sit on the typedef or on the record
 * the typedef wraps. */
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

	if(!clang_Cursor_isNull(c_cur))
		clang_visitChildren(c_cur, c_visitor, r_data);

	if(!clang_Cursor_isNull(CANON_CUR))
		clang_visitChildren(CANON_CUR, c_visitor, r_data);

	if(!clang_Cursor_isNull(TYPE_CUR))
		clang_visitChildren(TYPE_CUR, c_visitor, r_data);

	if(!clang_Cursor_isNull(TYPE_CANON))
		clang_visitChildren(TYPE_CANON, c_visitor, r_data);
}

ae2f_unused static struct aclattr_img_marker_t aclattr_get_img_marker(
		CXCursor	c_cur,
		CXType		c_ty
		) {
	struct aclattr_img_marker_t M;

	memset(&M, 0, sizeof(M));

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

	/** a local variable's cursor does not expose its typedef's annotation;
	 * the reserved typedef name is the fallback. */
	if(!S.m_hit) {
		CXString T = clang_getTypeSpelling(c_ty);
		const char* c = clang_getCString(T);

		if(c && strstr(c, S.m_needle))
			S.m_hit = 1;

		clang_disposeString(T);
	}

	return S.m_hit;
}

ae2f_unused static aclspv_bool_t aclattr_is_sampled_img(CXCursor c_cur, CXType c_ty) {
	struct s_aclattr_text_scan_t S;

	S.m_needle	= "aclspv_sampled_img";
	S.m_hit		= 0;

	(void)s_aclattr_scan_all(c_cur, c_ty, s_aclattr_text_annot, &S);

	/** a local variable's cursor does not expose its typedef's annotation;
	 * the reserved typedef name is the fallback. */
	if(!S.m_hit) {
		CXString T = clang_getTypeSpelling(c_ty);
		const char* c = clang_getCString(T);

		if(c && strstr(c, S.m_needle))
			S.m_hit = 1;

		clang_disposeString(T);
	}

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
	int		N;

	unless(c_cur.kind == CXCursor_AnnotateAttr)
		return CXChildVisit_Recurse;

	TXT = clang_getCursorSpelling(c_cur);
	S = clang_getCString(TXT);

	if(!S) {
		clang_disposeString(TXT);
		return CXChildVisit_Continue;
	}

	if(!strstr(S, "aclspv_untyped_ptr")) {
		clang_disposeString(TXT);
		return CXChildVisit_Continue;
	}

	M->m_any = 1;
	N = sscanf(S, "aclspv_untyped_ptr ( %u )", &V);

	if(N != 1) {
		M->m_malformed = 1;
		clang_disposeString(TXT);
		return CXChildVisit_Break;
	}

	M->m_storage = (aclspv_wrd_t)V;
	clang_disposeString(TXT);
	return CXChildVisit_Break;
}

ae2f_unused static struct aclattr_untyped_ptr_marker_t
aclattr_get_untyped_ptr(CXCursor c_cur, CXType c_ty) {
	struct aclattr_untyped_ptr_marker_t M;

	memset(&M, 0, sizeof(M));

	(void)s_aclattr_scan_all(
			c_cur, c_ty
			, s_aclattr_untyped_ptr_annot
			, &M);

	return M;
}
