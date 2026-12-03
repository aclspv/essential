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

#include "./loc.h"

#include <aclmem.h>
#include <string.h>

/** 1 = failure; 0 = success (a missing file is not a failure: the record
 * simply carries no path). */
static aclspv_bool_t s_cursor_file(
		h_aclspv_diag_t		d,
		CXFile			c_file,
		aclspv_diag_pathidx_t*	wr_idx
		) {
	CXString		name;
	const char*		p;
	aclspv_diag_strview_t	view;
	aclspv_wrd_t		num;

	if(!c_file) {
		*wr_idx = (aclspv_diag_pathidx_t)0xFFFFFFFFu;
		return 0;
	}

	name = clang_getFileName(c_file);
	p = clang_getCString(name);

	if(!p || !p[0]) {
		clang_disposeString(name);
		*wr_idx = (aclspv_diag_pathidx_t)0xFFFFFFFFu;
		return 0;
	}

	num = (aclspv_wrd_t)strlen(p);
	view.m_p = p;
	view.m_sz = num;

	/** pushpath copies the bytes; the CXString can die right after. */
	*wr_idx = aclspv_diag_pushpath(d, view);

	clang_disposeString(name);

	return *wr_idx == (aclspv_diag_pathidx_t)0xFFFFFFFFu;
}

aclspv_diagelm_idx_t acldiag_push_cursor(
		h_aclspv_diag_t		d,
		CXCursor		c_cur,
		aclspv_diag_class_t	c_class,
		aclspv_diag_severity_t	c_severity,
		aclspv_diag_code_t	c_code,
		aclspv_diagelm_idx_t	c_parent,
		const char*		rd_msg,
		aclspv_wrd_t		c_msg_num
		) {
	aclspv_diagelm_t	seed;
	aclspv_diag_strview_t	msg;
	CXSourceRange		range;
	CXSourceLocation	start, end;
	CXFile			file_begin, file_end;
	unsigned		line_begin, col_begin, off_begin;
	unsigned		line_end, col_end, off_end;

	ae2f_ifnezerr_strict(!d || clang_Cursor_isNull(c_cur))
		return (aclspv_diagelm_idx_t)0xFFFFFFFFu;

	aclmemzero(&seed, sizeof(seed));
	seed.m_class = c_class;
	seed.m_severity = c_severity;
	seed.m_code = c_code;
	seed.m_parent = c_parent;

	range = clang_getCursorExtent(c_cur);

	if(clang_Range_isNull(range)) {
		start = clang_getCursorLocation(c_cur);
		clang_getFileLocation(start, &file_begin
				, &line_begin, &col_begin, &off_begin);

		if(s_cursor_file(d, file_begin, &seed.m_file))
			return (aclspv_diagelm_idx_t)0xFFFFFFFFu;

		seed.m_begin_line = (aclspv_diag_pos_t)line_begin;
		seed.m_begin_col = (aclspv_diag_pos_t)col_begin;
		seed.m_end_line = (aclspv_diag_pos_t)line_begin;
		seed.m_end_col = (aclspv_diag_pos_t)col_begin;
	} else {
		start = clang_getRangeStart(range);
		end = clang_getRangeEnd(range);

		clang_getFileLocation(start, &file_begin
				, &line_begin, &col_begin, &off_begin);
		clang_getFileLocation(end, &file_end
				, &line_end, &col_end, &off_end);

		if(s_cursor_file(d, file_begin, &seed.m_file))
			return (aclspv_diagelm_idx_t)0xFFFFFFFFu;

		seed.m_begin_line = (aclspv_diag_pos_t)line_begin;
		seed.m_begin_col = (aclspv_diag_pos_t)col_begin;

		if(file_begin != file_end) {
			/** a macro crossed files: keep a point at the start. */
			seed.m_end_line = (aclspv_diag_pos_t)line_begin;
			seed.m_end_col = (aclspv_diag_pos_t)col_begin;
		} else {
			/** clang's range end is the last character, inclusive. */
			seed.m_end_line = (aclspv_diag_pos_t)line_end;
			seed.m_end_col = (aclspv_diag_pos_t)col_end;
		}
	}

	msg.m_p = rd_msg;
	msg.m_sz = c_msg_num;

	return aclspv_diag_pushelm(d, &seed, msg);
}

aclspv_diagelm_idx_t acldiag_push_msg(
		h_aclspv_diag_t		d,
		aclspv_diag_class_t	c_class,
		aclspv_diag_severity_t	c_severity,
		aclspv_diag_code_t	c_code,
		aclspv_diagelm_idx_t	c_parent,
		const char*		rd_msg,
		aclspv_wrd_t		c_msg_num
		) {
	aclspv_diagelm_t	seed;
	aclspv_diag_strview_t	msg;

	aclmemzero(&seed, sizeof(seed));
	seed.m_file = (aclspv_diag_pathidx_t)0xFFFFFFFFu;
	seed.m_severity = c_severity;
	seed.m_class = c_class;
	seed.m_code = c_code;
	seed.m_parent = c_parent;

	msg.m_p = rd_msg;
	msg.m_sz = c_msg_num;

	return aclspv_diag_pushelm(d, &seed, msg);
}
