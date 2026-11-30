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

/** @file qcom.h
 *
 * the QCOM texture decorations a declaration may carry:
 *
 *   aclspv_qcom_weight_texture
 *   aclspv_qcom_blk_match_texture
 *   aclspv_qcom_blk_match_sampler
 *
 * the marker may sit on the parameter declaration or on the typedef/type it
 * uses; the scanner looks through a pointer or array at the named type, so a
 * marked struct behind a StorageBuffer pointer is found too.
 * */

#ifndef	aclattr_qcom_h
#define	aclattr_qcom_h

#include <aclspv.h>
#include <string.h>

/** QCOM is a VENDOR lane: without `ACLSPV_SUPPORT_QCOM` in the build the
 * markers are not read at all, so an `aclspv_qcom_*` annotation is an ordinary
 * comment that decorates nothing. */
#if	__ACLSPV_SUPPORT_QCOM

#define	ACLATTR_QCOM_NONE	((aclspv_wrd_t)0xFFFFFFFFu)

struct s_aclattr_qcom_scan_t {
	aclspv_wrd_t	m_decor;
};

static enum CXChildVisitResult s_aclattr_qcom_annot(
		CXCursor			c_cur,
		ae2f_unused CXCursor		c_par,
		CXClientData			r_scan
		) {
	struct s_aclattr_qcom_scan_t* ae2f_restrict S = r_scan;
	CXString	TXT;
	const char*	T;

	unless(c_cur.kind == CXCursor_AnnotateAttr)
		return CXChildVisit_Recurse;

	TXT = clang_getCursorSpelling(c_cur);
	T = clang_getCString(TXT);

	if(T) {
		if(strstr(T, "aclspv_qcom_weight_texture"))
			S->m_decor = (aclspv_wrd_t)SpvDecorationWeightTextureQCOM;
		else if(strstr(T, "aclspv_qcom_blk_match_texture"))
			S->m_decor = (aclspv_wrd_t)SpvDecorationBlockMatchTextureQCOM;
		else if(strstr(T, "aclspv_qcom_blk_match_sampler"))
			S->m_decor = (aclspv_wrd_t)SpvDecorationBlockMatchSamplerQCOM;
	}

	clang_disposeString(TXT);
	return S->m_decor != ACLATTR_QCOM_NONE
		? CXChildVisit_Break
		: CXChildVisit_Continue;
}


static void s_aclattr_qcom_visit(
		CXCursor	c_cur,
		struct s_aclattr_qcom_scan_t* ae2f_restrict r_scan
		) {
	if(!clang_Cursor_isNull(c_cur))
		(void)clang_visitChildren(c_cur, s_aclattr_qcom_annot, r_scan);
}

/** the type behind a pointer or array, as written. */
static CXType s_aclattr_qcom_inner(CXType c_ty) {
	if(c_ty.kind == CXType_Pointer)
		return clang_getPointeeType(c_ty);

	if(c_ty.kind == CXType_ConstantArray
			|| c_ty.kind == CXType_IncompleteArray)
		return clang_getArrayElementType(c_ty);

	return c_ty;
}

ae2f_unused static aclspv_wrd_t aclattr_get_qcom_decor(
		CXCursor	c_cur,
		CXType		c_ty
		) {
	struct s_aclattr_qcom_scan_t S;
	const CXType CANON	= clang_getCanonicalType(c_ty);
	const CXType INNER	= s_aclattr_qcom_inner(c_ty);
	const CXType INNER_C	= clang_getCanonicalType(INNER);
	const CXCursor CANON_CUR= clang_getCanonicalCursor(c_cur);

	S.m_decor = ACLATTR_QCOM_NONE;

	s_aclattr_qcom_visit(c_cur, &S);
	s_aclattr_qcom_visit(CANON_CUR, &S);
	s_aclattr_qcom_visit(clang_getTypeDeclaration(c_ty), &S);
	s_aclattr_qcom_visit(clang_getTypeDeclaration(CANON), &S);
	s_aclattr_qcom_visit(clang_getTypeDeclaration(INNER), &S);
	s_aclattr_qcom_visit(clang_getTypeDeclaration(INNER_C), &S);

	return S.m_decor;
}

#endif	/* __ACLSPV_SUPPORT_QCOM */

#endif
