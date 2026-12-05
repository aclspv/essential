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

/** @file specid.h */

#ifndef lib_attr_specid_h
#define lib_attr_specid_h

#include <ae2f/Keys.h>
#include <string.h>
#include <aclspv.h>
#include <aclscan/scan.h>

struct aclattr_specid_t {
	h_aclspv_ctx_t	m_ctx;
	aclspv_wrd_t	m_specid;
};

static enum CXChildVisitResult	s_attr_specid(CXCursor h_cur, ae2f_unused CXCursor h_parent, CXClientData ae2f_restrict wr_specid) {
	struct aclattr_specid_t* ae2f_restrict S = wr_specid;
	CXString	TEXT;
	const char*	src;

	if(S->m_specid != 0xFFFFFFFF)
		return CXChildVisit_Break;

	unless(h_cur.kind == CXCursor_AnnotateAttr) return CXChildVisit_Recurse;
	TEXT = clang_getCursorSpelling(h_cur);
	src = clang_getCString(TEXT);

	if(!src) {
		clang_disposeString(TEXT);
		return CXChildVisit_Recurse;
	}

	{
		aclspv_wrd_t V = 0;

		if(aclscan_tag_u32_at(S->m_ctx, h_cur, src, (aclspv_wrd_t)strlen(src)
				, "aclspv_specid"
				, (aclspv_wrd_t)(sizeof("aclspv_specid") - 1u)
				, &V) != ACLSCAN_OK) {
			clang_disposeString(TEXT);
			return CXChildVisit_Continue;
		}

		S->m_specid = V;
	}

	clang_disposeString(TEXT);
	return CXChildVisit_Break;
}

#endif
