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

#ifndef	aclattr_execmode_h
#define	aclattr_execmode_h

#include <aclspv.h>
#include <aclscan/scan.h>
#include <string.h>

/** the LocalSize operands of one `aclspv_execmode3(17, ...)` marker. */
struct aclattr_execmode_localsize_t {
	h_aclspv_ctx_t	m_ctx;
	unsigned	m_0, m_1, m_2;
	unsigned	m_flag_specid;
	aclspv_bool_t	m_found;
};

/** find the LocalSize execution mode on a function.  An explicit
 * `aclspv_wrkgroup_size` stays the first choice; this is the fallback source
 * for the WorkgroupSize built-in. */
static enum CXChildVisitResult aclattr_execmode_localsize(
		CXCursor			c_cur,
		ae2f_unused CXCursor		c_par,
		CXClientData			r_data
		) {
	struct aclattr_execmode_localsize_t* ae2f_restrict R = r_data;
	CXString	ATTR;
	const char*	src;
	aclspv_wrd2_t	OP;
	aclspv_wrd2_t	V[3];
	char		F[3];

	if(c_cur.kind != CXCursor_AnnotateAttr)
		return CXChildVisit_Continue;

	ATTR = clang_getCursorSpelling(c_cur);
	src = clang_getCString(ATTR);

	if(!src || aclscan_tag_u64_marked_n_at(R->m_ctx, c_cur, src, (aclspv_wrd_t)strlen(src)
			, "aclspv_execmode3"
			, (aclspv_wrd_t)(sizeof("aclspv_execmode3") - 1u)
			, &OP, V, F, (aclspv_wrd_t)3)) {
		clang_disposeString(ATTR);
		return CXChildVisit_Continue;
	}

	if(OP == (aclspv_wrd2_t)SpvExecutionModeLocalSize) {
		R->m_0 = (unsigned)V[0];
		R->m_1 = (unsigned)V[1];
		R->m_2 = (unsigned)V[2];
		R->m_flag_specid = (unsigned)(F[0] == '&')
			| (unsigned)((F[1] == '&') << 1)
			| (unsigned)((F[2] == '&') << 2);
		R->m_found = 1;
	}

	clang_disposeString(ATTR);
	return R->m_found ? CXChildVisit_Break : CXChildVisit_Continue;
}

#endif
