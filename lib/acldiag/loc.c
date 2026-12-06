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
#include <aclctx/err.h>
#include <string.h>

void acldiag_reject_cursor(
		h_aclspv_ctx_t		h_ctx,
		CXCursor		c_cur,
		aclspv_diag_code_t	c_code,
		const char*		rd_msg,
		aclspv_wrd_t		c_msg_num
		) {
	if(!h_ctx) return;

	if(h_ctx->m_diag)
		(void)acldiag_push_cursor(h_ctx->m_diag
				, c_cur
				, ACLSPV_DIAG_CLASS_REJECT
				, ACLSPV_DIAG_SEVERITY_ERR
				, c_code
				, (aclspv_diagelm_idx_t)0xFFFFFFFFu
				, rd_msg, c_msg_num);

	_aclctx_err(h_ctx, ACLSPV_COMPILE_REJECT);
}

void acldiag_reject_cursor_point(
		h_aclspv_ctx_t		h_ctx,
		CXCursor		c_cur,
		aclspv_diag_code_t	c_code,
		const char*		rd_msg,
		aclspv_wrd_t		c_msg_num
		) {
	if(!h_ctx) return;

	if(h_ctx->m_diag)
		(void)acldiag_push_cursor_point(h_ctx->m_diag
				, c_cur
				, ACLSPV_DIAG_CLASS_REJECT
				, ACLSPV_DIAG_SEVERITY_ERR
				, c_code
				, (aclspv_diagelm_idx_t)0xFFFFFFFFu
				, rd_msg, c_msg_num);

	_aclctx_err(h_ctx, ACLSPV_COMPILE_REJECT);
}

void acldiag_reject_range(
		h_aclspv_ctx_t		h_ctx,
		CXSourceRange		c_range,
		aclspv_diag_code_t	c_code,
		const char*		rd_msg,
		aclspv_wrd_t		c_msg_num
		) {
	if(!h_ctx) return;

	if(h_ctx->m_diag)
		(void)acldiag_push_range(h_ctx->m_diag
				, c_range
				, ACLSPV_DIAG_CLASS_REJECT
				, ACLSPV_DIAG_SEVERITY_ERR
				, c_code
				, (aclspv_diagelm_idx_t)0xFFFFFFFFu
				, rd_msg, c_msg_num);

	_aclctx_err(h_ctx, ACLSPV_COMPILE_REJECT);
}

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

aclspv_diagelm_idx_t acldiag_push_range(
		h_aclspv_diag_t	d,
		CXSourceRange		c_range,
		aclspv_diag_class_t	c_class,
		aclspv_diag_severity_t	c_severity,
		aclspv_diag_code_t	c_code,
		aclspv_diagelm_idx_t	c_parent,
		const char*	rd_msg,
		aclspv_wrd_t	c_msg_num
		) {
	aclspv_diagelm_t	seed;
	aclspv_diag_strview_t	msg;
	CXSourceLocation	start, end;
	CXFile			file_begin, file_end;
	unsigned		line_begin, col_begin, off_begin;
	unsigned		line_end, col_end, off_end;

	ae2f_ifnezerr_strict(!d || clang_Range_isNull(c_range))
		return (aclspv_diagelm_idx_t)0xFFFFFFFFu;

	aclmemzero(&seed, sizeof(seed));
	seed.m_class = c_class;
	seed.m_severity = c_severity;
	seed.m_code = c_code;
	seed.m_parent = c_parent;

	start = clang_getRangeStart(c_range);
	end = clang_getRangeEnd(c_range);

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
		seed.m_end_line = (aclspv_diag_pos_t)line_end;
		seed.m_end_col = (aclspv_diag_pos_t)col_end;
	}

	msg.m_p = rd_msg;
	msg.m_sz = c_msg_num;

	return aclspv_diag_pushelm(d, &seed, msg);
}

aclspv_diagelm_idx_t acldiag_push_cursor_point(
		h_aclspv_diag_t	d,
		CXCursor	c_cur,
		aclspv_diag_class_t	c_class,
		aclspv_diag_severity_t	c_severity,
		aclspv_diag_code_t	c_code,
		aclspv_diagelm_idx_t	c_parent,
		const char*	rd_msg,
		aclspv_wrd_t	c_msg_num
		) {
	aclspv_diagelm_t	seed;
	aclspv_diag_strview_t	msg;
	CXSourceLocation	loc;
	CXFile			file;
	unsigned		line, col, off;

	ae2f_ifnezerr_strict(!d || clang_Cursor_isNull(c_cur))
		return (aclspv_diagelm_idx_t)0xFFFFFFFFu;

	aclmemzero(&seed, sizeof(seed));
	seed.m_class = c_class;
	seed.m_severity = c_severity;
	seed.m_code = c_code;
	seed.m_parent = c_parent;

	loc = clang_getCursorLocation(c_cur);
	clang_getFileLocation(loc, &file, &line, &col, &off);

	if(s_cursor_file(d, file, &seed.m_file))
		return (aclspv_diagelm_idx_t)0xFFFFFFFFu;

	seed.m_begin_line = (aclspv_diag_pos_t)line;
	seed.m_begin_col = (aclspv_diag_pos_t)col;
	seed.m_end_line = (aclspv_diag_pos_t)line;
	seed.m_end_col = (aclspv_diag_pos_t)col;

	msg.m_p = rd_msg;
	msg.m_sz = c_msg_num;

	return aclspv_diag_pushelm(d, &seed, msg);
}

aclspv_bool_t acldiag_edit_insert_cursor(
		CXCursor			c_cur,
		const char*			rd_text,
		aclspv_wrd_t			c_text_num,
		aclspv_diag_edit_seed_t* ae2f_restrict	wr_edit
		) {
	CXSourceLocation	loc;
	CXFile			file;
	unsigned		line, col, off;

	if(!wr_edit || (!rd_text && c_text_num) || clang_Cursor_isNull(c_cur))
		return 1;

	loc = clang_getCursorLocation(c_cur);
	clang_getFileLocation(loc, &file, &line, &col, &off);

	if(!file || !line || !col)
		return 1;

	wr_edit->m_begin_line = (aclspv_diag_pos_t)line;
	wr_edit->m_begin_col = (aclspv_diag_pos_t)col;
	wr_edit->m_end_line = (aclspv_diag_pos_t)line;
	wr_edit->m_end_col = (aclspv_diag_pos_t)col;
	wr_edit->m_text.m_p = rd_text;
	wr_edit->m_text.m_sz = c_text_num;

	return 0;
}

aclspv_bool_t acldiag_edit_replace_cursor(
		CXCursor			c_cur,
		const char*			rd_text,
		aclspv_wrd_t			c_text_num,
		aclspv_diag_edit_seed_t* ae2f_restrict	wr_edit
		) {
	CXSourceRange		range;
	CXSourceLocation	start, end;
	CXFile			file_begin, file_end;
	unsigned		line_begin, col_begin, off_begin;
	unsigned		line_end, col_end, off_end;

	if(!wr_edit || (!rd_text && c_text_num) || clang_Cursor_isNull(c_cur))
		return 1;

	range = clang_getCursorExtent(c_cur);
	if(clang_Range_isNull(range))
		return 1;

	start = clang_getRangeStart(range);
	end = clang_getRangeEnd(range);

	clang_getFileLocation(start, &file_begin
			, &line_begin, &col_begin, &off_begin);
	clang_getFileLocation(end, &file_end
			, &line_end, &col_end, &off_end);

	if(!file_begin || !file_end || file_begin != file_end)
		return 1;
	if(!line_begin || !col_begin || !line_end || !col_end)
		return 1;

	wr_edit->m_begin_line = (aclspv_diag_pos_t)line_begin;
	wr_edit->m_begin_col = (aclspv_diag_pos_t)col_begin;
	wr_edit->m_end_line = (aclspv_diag_pos_t)line_end;
	wr_edit->m_end_col = (aclspv_diag_pos_t)(col_end + 1u);
	wr_edit->m_text.m_p = rd_text;
	wr_edit->m_text.m_sz = c_text_num;

	return 0;
}

aclspv_bool_t acldiag_edit_insert_cursor_end(
		CXCursor			c_cur,
		const char*			rd_text,
		aclspv_wrd_t			c_text_num,
		aclspv_diag_edit_seed_t* ae2f_restrict	wr_edit
		) {
	CXSourceRange		range;
	CXSourceLocation	end;
	CXFile			file;
	unsigned		line, col, off;

	if(!wr_edit || (!rd_text && c_text_num) || clang_Cursor_isNull(c_cur))
		return 1;

	range = clang_getCursorExtent(c_cur);
	if(clang_Range_isNull(range))
		return 1;

	end = clang_getRangeEnd(range);
	clang_getFileLocation(end, &file, &line, &col, &off);

	if(!file || !line || !col)
		return 1;

	wr_edit->m_begin_line = (aclspv_diag_pos_t)line;
	wr_edit->m_begin_col = (aclspv_diag_pos_t)(col + 1u);
	wr_edit->m_end_line = (aclspv_diag_pos_t)line;
	wr_edit->m_end_col = (aclspv_diag_pos_t)(col + 1u);
	wr_edit->m_text.m_p = rd_text;
	wr_edit->m_text.m_sz = c_text_num;

	return 0;
}

aclspv_bool_t acldiag_edit_remove_cursor(
		CXCursor			c_cur,
		aclspv_diag_edit_seed_t* ae2f_restrict	wr_edit
		) {
	return acldiag_edit_replace_cursor(c_cur, 0, 0, wr_edit);
}

struct s_child_search {
	enum CXCursorKind	m_kind;
	CXCursor		m_found;
};

static enum CXChildVisitResult s_child_find(
		CXCursor	c_cur,
		ae2f_unused CXCursor	c_parent,
		CXClientData	c_data
		) {
	struct s_child_search* s = c_data;

	if(c_cur.kind != s->m_kind)
		return CXChildVisit_Continue;

	s->m_found = c_cur;
	return CXChildVisit_Break;
}

CXCursor acldiag_find_child(CXCursor c_cur, enum CXCursorKind c_kind) {
	struct s_child_search s;

	s.m_kind = c_kind;
	s.m_found = clang_getNullCursor();

	clang_visitChildren(c_cur, s_child_find, &s);
	return s.m_found;
}


aclspv_diagelm_idx_t acldiag_reject_cursor_fix(
		h_aclspv_ctx_t		h_ctx,
		CXCursor		c_cur,
		aclspv_diag_code_t	c_code,
		const char*		rd_msg,
		aclspv_wrd_t		c_msg_num,
		aclspv_diag_fix_kind_t	c_kind,
		const aclspv_diag_edit_seed_t* ae2f_restrict rd_edits,
		aclspv_wrd_t		c_edit_num
		) {
	aclspv_diagelm_idx_t	idx = (aclspv_diagelm_idx_t)0xFFFFFFFFu;
	aclspv_diag_fix_seed_t	seed;

	if(!h_ctx) return idx;

	if(h_ctx->m_diag) {
		idx = acldiag_push_cursor_point(h_ctx->m_diag
				, c_cur
				, ACLSPV_DIAG_CLASS_REJECT
				, ACLSPV_DIAG_SEVERITY_ERR
				, c_code
				, (aclspv_diagelm_idx_t)0xFFFFFFFFu
				, rd_msg, c_msg_num);

		if(idx != (aclspv_diagelm_idx_t)0xFFFFFFFFu) {
			aclmemzero(&seed, sizeof(seed));
			seed.m_kind = c_kind;
			seed.m_preferred = 1;

			(void)aclspv_diag_pushfix(h_ctx->m_diag
					, idx
					, &seed
					, rd_edits
					, c_edit_num);
		}
	}

	_aclctx_err(h_ctx, ACLSPV_COMPILE_REJECT);
	return idx;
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

static aclspv_diagelm_idx_t s_pushcat(
		h_aclspv_diag_t		d,
		CXCursor		c_cur,
		aclspv_bool_t		c_use_cursor,
		aclspv_diag_class_t	c_class,
		aclspv_diag_severity_t	c_severity,
		aclspv_diag_code_t	c_code,
		aclspv_diagelm_idx_t	c_parent,
		const char*		rd_prefix,
		const char*		rd_name
		) {
	x_aclspv_vec		buf;
	aclspv_wrd_t		prefix_n;
	aclspv_wrd_t		name_n;
	aclspv_wrd_t		total;
	aclspv_diagelm_idx_t	ret;

	if(!d) return (aclspv_diagelm_idx_t)0xFFFFFFFFu;

	prefix_n = rd_prefix ? (aclspv_wrd_t)strlen(rd_prefix) : 0;
	name_n = rd_name ? (aclspv_wrd_t)strlen(rd_name) : 0;
	total = prefix_n + name_n;

	if(total < prefix_n)
		return (aclspv_diagelm_idx_t)0xFFFFFFFFu;

	aclmem_init2(&buf, &d->m_usrcfg);

	if(aclmem_cgrow(&buf, total)) {
		aclmem_fini(&buf);
		return (aclspv_diagelm_idx_t)0xFFFFFFFFu;
	}

	if(prefix_n)
		aclmemcpy(buf.m_p, rd_prefix, prefix_n);
	if(name_n)
		aclmemcpy((char*)buf.m_p + prefix_n, rd_name, name_n);
	buf.m_sz = total;

	ret = c_use_cursor
		? acldiag_push_cursor(d, c_cur
				, c_class, c_severity, c_code, c_parent
				, (const char*)buf.m_p, total)
		: acldiag_push_msg(d
				, c_class, c_severity, c_code, c_parent
				, (const char*)buf.m_p, total);

	aclmem_fini(&buf);
	return ret;
}

aclspv_diagelm_idx_t acldiag_push_msgcat(
		h_aclspv_diag_t		d,
		aclspv_diag_class_t	c_class,
		aclspv_diag_severity_t	c_severity,
		aclspv_diag_code_t	c_code,
		aclspv_diagelm_idx_t	c_parent,
		const char*		rd_prefix,
		const char*		rd_name
		) {
	return s_pushcat(d, clang_getNullCursor(), 0
			, c_class, c_severity, c_code, c_parent
			, rd_prefix, rd_name);
}

void acldiag_config_cursor(
		h_aclspv_ctx_t		h_ctx,
		CXCursor		c_cur,
		aclspv_diag_code_t	c_code,
		const char*		rd_msg,
		aclspv_wrd_t		c_msg_num
		) {
	if(!h_ctx) return;

	if(h_ctx->m_diag) {
		if(clang_Cursor_isNull(c_cur))
			(void)acldiag_push_msg(h_ctx->m_diag
					, ACLSPV_DIAG_CLASS_CONFIG
					, ACLSPV_DIAG_SEVERITY_ERR
					, c_code
					, (aclspv_diagelm_idx_t)0xFFFFFFFFu
					, rd_msg, c_msg_num);
		else
			(void)acldiag_push_cursor(h_ctx->m_diag
					, c_cur
					, ACLSPV_DIAG_CLASS_CONFIG
					, ACLSPV_DIAG_SEVERITY_ERR
					, c_code
					, (aclspv_diagelm_idx_t)0xFFFFFFFFu
					, rd_msg, c_msg_num);
	}

	_aclctx_err(h_ctx, ACLSPV_COMPILE_CONFIG);
}

void acldiag_configcat_cursor(
		h_aclspv_ctx_t		h_ctx,
		CXCursor		c_cur,
		aclspv_diag_code_t	c_code,
		const char*		rd_prefix,
		const char*		rd_name
		) {
	if(!h_ctx) return;

	if(h_ctx->m_diag)
		(void)s_pushcat(h_ctx->m_diag, c_cur
				, (aclspv_bool_t)!clang_Cursor_isNull(c_cur)
				, ACLSPV_DIAG_CLASS_CONFIG
				, ACLSPV_DIAG_SEVERITY_ERR
				, c_code
				, (aclspv_diagelm_idx_t)0xFFFFFFFFu
				, rd_prefix, rd_name);

	_aclctx_err(h_ctx, ACLSPV_COMPILE_CONFIG);
}

void acldiag_config(
		h_aclspv_ctx_t		h_ctx,
		aclspv_diag_code_t	c_code,
		const char*		rd_msg,
		aclspv_wrd_t		c_msg_num
		) {
	if(!h_ctx) return;

	if(h_ctx->m_diag)
		(void)acldiag_push_msg(h_ctx->m_diag
				, ACLSPV_DIAG_CLASS_CONFIG
				, ACLSPV_DIAG_SEVERITY_ERR
				, c_code
				, (aclspv_diagelm_idx_t)0xFFFFFFFFu
				, rd_msg, c_msg_num);

	_aclctx_err(h_ctx, ACLSPV_COMPILE_CONFIG);
}

void acldiag_configcat(
		h_aclspv_ctx_t		h_ctx,
		aclspv_diag_code_t	c_code,
		const char*		rd_prefix,
		const char*		rd_name
		) {
	if(!h_ctx) return;

	if(h_ctx->m_diag)
		(void)acldiag_push_msgcat(h_ctx->m_diag
				, ACLSPV_DIAG_CLASS_CONFIG
				, ACLSPV_DIAG_SEVERITY_ERR
				, c_code
				, (aclspv_diagelm_idx_t)0xFFFFFFFFu
				, rd_prefix, rd_name);

	_aclctx_err(h_ctx, ACLSPV_COMPILE_CONFIG);
}

void acldiag_reject(
		h_aclspv_ctx_t		h_ctx,
		aclspv_diag_code_t	c_code,
		const char*		rd_msg,
		aclspv_wrd_t		c_msg_num
		) {
	if(!h_ctx) return;

	if(h_ctx->m_diag)
		(void)acldiag_push_msg(h_ctx->m_diag
				, ACLSPV_DIAG_CLASS_REJECT
				, ACLSPV_DIAG_SEVERITY_ERR
				, c_code
				, (aclspv_diagelm_idx_t)0xFFFFFFFFu
				, rd_msg, c_msg_num);

	_aclctx_err(h_ctx, ACLSPV_COMPILE_REJECT);
}
