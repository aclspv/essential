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

#ifndef	aclattr_cooptrans_h
#define aclattr_cooptrans_h

#include <aclspv.h>
#include <stdio.h>
#include <string.h>

static enum CXChildVisitResult s_aclattr_cooptrans_annot(
		CXCursor			c_cur,
		ae2f_unused CXCursor		c_par,
		CXClientData			r_flag
		) {
	aclspv_bool_t* ae2f_restrict FLAG = r_flag;
	CXString	TXT;
	const char*	S;

	unless(c_cur.kind == CXCursor_AnnotateAttr)
		return CXChildVisit_Continue;

	TXT = clang_getCursorSpelling(c_cur);
	S = clang_getCString(TXT);

	if(S && strstr(S, "aclspv_mat_coop_transpose")) {
		*FLAG = 1;
		clang_disposeString(TXT);
		return CXChildVisit_Break;
	}

	clang_disposeString(TXT);
	return CXChildVisit_Continue;
}

/** 1 when the function a call names is marked `aclspv_mat_coop_transpose`.
 *
 * the flag belongs to the CALL, not to a type: the extension decorates the
 * conversion INSTRUCTION with `CooperativeMatrixTransposeEXT`, so it is read
 * from the callee's declaration and carried to the carve — like a layout,
 * which is a property of a declaration rather than of a type.
 *
 * @param c_cur the call, or the callee's declaration
 * */
static aclspv_bool_t aclattr_mat_coop_transpose(CXCursor c_cur) {
	aclspv_bool_t	FLAG = 0;
	CXCursor	CALLEE;

	CALLEE = clang_getCursorReferenced(c_cur);

	unless(clang_Cursor_isNull(CALLEE))
		c_cur = CALLEE;

	clang_visitChildren(c_cur, s_aclattr_cooptrans_annot, &FLAG);

	return FLAG;
}

#endif
