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

#ifndef	aclattr_branchratio_h
#define aclattr_branchratio_h

#include <aclspv.h>
#include <aclscan/scan.h>
#include <ae2f/Keys.h>
#include <util/log.h>
#include <string.h>

struct aclattr_bratio_t {
	h_aclspv_ctx_t	m_ctx;
	aclspv_wrd_t*	m_ratio;
};

/** 
 * @param wr_ratio : aclattr_bratio_t { ctx, aclspv_wrd_t[2] }
 * */
static enum CXChildVisitResult	s_aclattr_bratio(
		CXCursor h_cur,
		ae2f_unused CXCursor h_parent,
		CXClientData ae2f_restrict wr_ratio) {
	struct aclattr_bratio_t* ae2f_restrict B = wr_ratio;
	CXString		ATTR_KIND;
	const char*		src;
	aclspv_wrd_t		V[2];

	unless(h_cur.kind == CXCursor_AnnotateAttr)
		return CXChildVisit_Recurse;

	ATTR_KIND = clang_getCursorSpelling(h_cur);
	src = clang_getCString(ATTR_KIND);

	dbg_puts("[s_aclattr_bratio]");
	dbg_puts(ATTR_KIND.data);

	if(!src || aclscan_tag_u32x2_at(B->m_ctx, h_cur, src, (aclspv_wrd_t)strlen(src)
			, "aclspv_bratio"
			, (aclspv_wrd_t)(sizeof("aclspv_bratio") - 1u)
			, V)) {
		clang_disposeString(ATTR_KIND);
		return CXChildVisit_Recurse;
	}

	dbg_puts("s_attr_bratio::detected");
	clang_disposeString(ATTR_KIND);

	B->m_ratio[0] = V[0];
	B->m_ratio[1] = V[1];
	return CXChildVisit_Break;
}
#endif
