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

/** @file nbar.h
 *
 * `aclspv_nbar`: a declaration carrying this marker spells a NAMED BARRIER,
 * the opaque `OpTypeNamedBarrier` object, even though c spells it as a void
 * pointer. it is an abstract value: zero size, and it never lives in memory.
 * */

#ifndef	aclattr_nbar_h
#define aclattr_nbar_h

#include <aclspv.h>
#include <string.h>
#include <aclattr/visit_all.h>

static enum CXChildVisitResult s_aclattr_nbar(
		CXCursor			c_cur,
		ae2f_unused CXCursor		c_par,
		CXClientData			r_hit
		) {
	aclspv_bool_t* ae2f_restrict H = r_hit;

	unless(c_cur.kind == CXCursor_AnnotateAttr)
		return CXChildVisit_Recurse;

	{
		CXString	TXT	= clang_getCursorSpelling(c_cur);
		const char*	S	= clang_getCString(TXT);

		/** matched by PREFIX: an `aclspv_` name tolerates a suffix, so a later
		 * `aclspv_nbar(...)` variant still names this type. */
		if(S && !strncmp(S, "aclspv_nbar", 11))
			*H = 1;

		clang_disposeString(TXT);
	}

	return *H ? CXChildVisit_Break : CXChildVisit_Continue;
}

/** 1 when the declaration carries the `aclspv_nbar` marker.
 *
 * the marker sits on the declaration, on the typedef that names the type, or
 * on the type behind it — a named barrier is spelled through a typedef, and the
 * type builder may already be handed its canonical pointer. one traversal
 * covers all of those, typedef chains included.
 * */
static aclspv_bool_t aclattr_is_nbar(CXCursor c_cur, CXType c_ty) {
	aclspv_bool_t H = 0;

	aclattr_visit_all(c_cur, c_ty, s_aclattr_nbar, &H);

	return H;
}

#endif
