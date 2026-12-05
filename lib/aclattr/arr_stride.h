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

/** @file arr_stride.h
 *
 * `aclspv_arr_stride(n)`: the array's own step, in bytes.
 *
 * an array's stride is derived from its element's size and the layout
 * (std430 keeps it, std140 rounds it to 16). a buffer whose host side packs the
 * elements differently needs to say so, and this is that statement: the
 * `ArrayStride` decoration and the array's size both take it verbatim.
 * */

#ifndef	aclattr_arr_stride_h
#define	aclattr_arr_stride_h

#include <aclspv.h>
#include <aclscan/scan.h>
#include <string.h>

/** the stride the declaration names, or 0xFFFFFFFF when it names none. */
static aclspv_wrd_t aclattr_get_arr_stride(
		CXCursor		c_cur,
		ae2f_unused CXType	c_ty,
		const h_aclspv_ctx_t	h_ctx
		) {
	aclspv_wrd2_t	N = 0;
	CXString	TXT;
	const char*	S;

	unless(c_cur.kind == CXCursor_AnnotateAttr)
		return 0xFFFFFFFF;

	TXT = clang_getCursorSpelling(c_cur);
	S = clang_getCString(TXT);

	if(!S || aclscan_tag_u64_at(h_ctx, c_cur, S, (aclspv_wrd_t)strlen(S)
			, "aclspv_arr_stride"
			, (aclspv_wrd_t)(sizeof("aclspv_arr_stride") - 1u)
			, &N) != ACLSCAN_OK) {
		clang_disposeString(TXT);
		return 0xFFFFFFFF;
	}

	clang_disposeString(TXT);
	return (aclspv_wrd_t)N;
}

struct s_aclattr_arr_stride_t {
	h_aclspv_ctx_t	m_ctx;
	aclspv_wrd_t	m_stride;
};

static enum CXChildVisitResult s_aclattr_arr_stride(
		CXCursor			c_cur,
		ae2f_unused CXCursor		c_par,
		CXClientData			rdwr_stride
		) {
	struct s_aclattr_arr_stride_t* ae2f_restrict S = rdwr_stride;

	S->m_stride = aclattr_get_arr_stride(
			c_cur, clang_getCursorType(c_cur), S->m_ctx);

	unless(S->m_stride != 0xFFFFFFFF)
		return CXChildVisit_Continue;

	return CXChildVisit_Break;
}

/** read the stride the declaration names.
 *
 * the marker may sit on the declaration, on the typedef that names the type, or
 * on the type behind it — an array is usually spelled through a typedef.
 * */
ae2f_inline_f static aclspv_wrd_t aclattr_find_arr_stride(
		CXCursor		c_cur,
		CXType			c_ty,
		const h_aclspv_ctx_t	h_ctx
		) {
	struct s_aclattr_arr_stride_t	S;
	CXType				INNER = c_ty;

	S.m_ctx = h_ctx;
	S.m_stride = 0xFFFFFFFF;

	clang_visitChildren(c_cur, s_aclattr_arr_stride, &S);

	if(S.m_stride != 0xFFFFFFFF)
		return S.m_stride;

	{
		const CXType OWN = clang_getCursorType(c_cur);

		clang_visitChildren(
				clang_getTypeDeclaration(OWN)
				, s_aclattr_arr_stride
				, &S);
	}

	if(S.m_stride != 0xFFFFFFFF)
		return S.m_stride;

	clang_visitChildren(
			clang_getTypeDeclaration(c_ty)
			, s_aclattr_arr_stride
			, &S);

	if(S.m_stride != 0xFFFFFFFF)
		return S.m_stride;

	/** the typedef that carries the marker may have been canonicalised away:
	 * look behind a pointer or array at what it names. */
	if(INNER.kind == CXType_Pointer)
		INNER = clang_getPointeeType(INNER);
	else if(INNER.kind == CXType_ConstantArray || INNER.kind == CXType_IncompleteArray)
		INNER = clang_getArrayElementType(INNER);

	clang_visitChildren(
			clang_getTypeDeclaration(INNER)
			, s_aclattr_arr_stride
			, &S);

	if(S.m_stride != 0xFFFFFFFF)
		return S.m_stride;

	clang_visitChildren(
			clang_getTypeDeclaration(clang_getCanonicalType(INNER))
			, s_aclattr_arr_stride
			, &S);

	return S.m_stride;
}

#endif
