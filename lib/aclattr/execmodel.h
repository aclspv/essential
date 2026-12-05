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

/** @file execmodel.h */

#ifndef	attr_execmodel_h
#define attr_execmodel_h

#include <ae2f/cc.h>
#include <string.h>
#include <aclspv.h>
#include <aclscan/scan.h>

/** 
 * @fn static enum CXChildVisitResult attr_execmodel(CXCursor h_cur, CXCursor h_parent, enum SpvExecutionModel_* ae2f_restrict wr_data)
 * */
static enum CXChildVisitResult s_attr_execmodel(CXCursor h_cur, ae2f_unused CXCursor h_parent, CXClientData ae2f_restrict wr_data) {
	CXString		TEXT;
	const char*		src;
	unsigned		EXECMDL = 0;

	if(*((enum SpvExecutionModel_* ae2f_restrict)wr_data) != SpvExecutionModelMax)
		return CXChildVisit_Break;

	unless(h_cur.kind == CXCursor_AnnotateAttr) return CXChildVisit_Recurse;
	TEXT = clang_getCursorSpelling(h_cur);
	src = clang_getCString(TEXT);

	if(!src) {
		clang_disposeString(TEXT);
		return CXChildVisit_Recurse;
	}

	if(aclscan_tag_u32(src, (aclspv_wrd_t)strlen(src)
			, "aclspv_execmodel"
			, (aclspv_wrd_t)(sizeof("aclspv_execmodel") - 1u)
			, (aclspv_wrd_t*)&EXECMDL)) {
		clang_disposeString(TEXT);
		return CXChildVisit_Recurse;
	}

	*((enum SpvExecutionModel_* ae2f_restrict)wr_data)
		= (enum SpvExecutionModel_)EXECMDL;

	clang_disposeString(TEXT);
	return CXChildVisit_Break;
}

#endif
