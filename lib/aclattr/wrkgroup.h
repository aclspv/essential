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

#ifndef	aclattr_wrkgroup_h
#define	aclattr_wrkgroup_h

struct aclattr_wrkgroup_prm {
	h_aclspv_ctx_t	m_ctx;
	unsigned	m_0, m_1, m_2, m_flag_specid;
};


#include <aclspv.h>
#include <aclscan/scan.h>
#include <ae2f/cc.h>
#include <string.h>
#include <util/log.h>
#include <aclattr/alias.h>

/**
 * @param wr_data	: struct aclattr_wrkgroup
 * */
static enum CXChildVisitResult aclattr_wrkgroup(CXCursor h_cur, ae2f_unused CXCursor h_parent, CXClientData ae2f_restrict wr_data) {
	CXString	ATTR_KIND;
#define	RETDATA	((struct aclattr_wrkgroup_prm* ae2f_restrict)(wr_data))
	const char*	src;
	aclspv_wrd_t	V[3];
	char		F[3];

	ATTR_KIND = clang_getCursorSpelling(h_cur);
	src = clang_getCString(ATTR_KIND);

	if(src && !aclscan_tag_u32_marked_n_at(RETDATA->m_ctx, h_cur, src, (aclspv_wrd_t)strlen(src)
				, "aclspv_wrkgroup_size_id"
				, (aclspv_wrd_t)(sizeof("aclspv_wrkgroup_size_id") - 1u)
				, V, F, (aclspv_wrd_t)3)) {
		RETDATA->m_0 = V[0];
		RETDATA->m_1 = V[1];
		RETDATA->m_2 = V[2];
		RETDATA->m_flag_specid = (unsigned)(F[0] == '&')
			| (unsigned)((F[1] == '&') << 1)
			| (unsigned)((F[2] == '&') << 2);

		clang_disposeString(ATTR_KIND);
		return CXChildVisit_Break;
	}

	else if(src != 0
			&& !aclscan_tag_u32x3_at(RETDATA->m_ctx, h_cur, src, (aclspv_wrd_t)strlen(src)
				, "aclspv_wrkgroup_size"
				, (aclspv_wrd_t)(sizeof("aclspv_wrkgroup_size") - 1u)
				, V)) {
		RETDATA->m_0 = V[0];
		RETDATA->m_1 = V[1];
		RETDATA->m_2 = V[2];
		RETDATA->m_flag_specid = 0;

		clang_disposeString(ATTR_KIND);
		return CXChildVisit_Break;
	}

#if __ACLSPV_ATTR_ALIASES
	/** clang exposes `__attribute__((reqd_work_group_size(...)))` as an
	 * unexposed attr with an empty spelling; its extent still names the
	 * attribute and its operands. */
	if(h_cur.kind == CXCursor_UnexposedAttr
			&& s_attr_wrkgroup_alias(h_cur
				, &RETDATA->m_0
				, &RETDATA->m_1
				, &RETDATA->m_2)) {
		RETDATA->m_flag_specid = 0;
		clang_disposeString(ATTR_KIND);
		return CXChildVisit_Break;
	}
#endif

	clang_disposeString(ATTR_KIND);
	return CXChildVisit_Continue;
#undef	RETDATA
}

#endif
