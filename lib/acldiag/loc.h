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

#ifndef	acldiag_loc_h
#define acldiag_loc_h

#include <acldef.h>
#include <aclspv/diag.h>
#include <clang-c/Index.h>

#ifdef __cplusplus
extern "C" {
#endif

/** push one diagnostic whose path and range come from `c_cur`.
 *
 * the location is read with clang_getFileLocation(): a macro argument or an
 * expansion site points at the user's source. the cursor's translation unit
 * must still be alive.
 *
 * `m_end_line`/`m_end_col` keep clang's range end (the last character is
 * inclusive). the LSP adapter owns the conversion to an exclusive range.
 *
 * a null extent or a missing file still pushes a record, but with
 * m_file = 0xFFFFFFFF and positions 0. a null cursor returns failure.
 *
 * `rd_msg`/`c_msg_num` is copied into the message arena before return.
 * returns the new element index, or 0xFFFFFFFF on allocation/fatal failure.
 * */
aclspv_diagelm_idx_t acldiag_push_cursor(
		h_aclspv_diag_t		d,
		CXCursor		c_cur,
		aclspv_diag_class_t	c_class,
		aclspv_diag_severity_t	c_severity,
		aclspv_diag_code_t	c_code,
		aclspv_diagelm_idx_t	c_parent,
		const char*		rd_msg,
		aclspv_wrd_t		c_msg_num
		);

/** push a record that names no source location. */
aclspv_diagelm_idx_t acldiag_push_msg(
		h_aclspv_diag_t		d,
		aclspv_diag_class_t	c_class,
		aclspv_diag_severity_t	c_severity,
		aclspv_diag_code_t	c_code,
		aclspv_diagelm_idx_t	c_parent,
		const char*		rd_msg,
		aclspv_wrd_t		c_msg_num
		);

/** push a message made of `rd_prefix` followed by `rd_name`. both are
 * NUL-terminated; the concatenation lives in a temporary vector and is
 * copied into the message arena before return. */
aclspv_diagelm_idx_t acldiag_push_msgcat(
		h_aclspv_diag_t		d,
		aclspv_diag_class_t	c_class,
		aclspv_diag_severity_t	c_severity,
		aclspv_diag_code_t	c_code,
		aclspv_diagelm_idx_t	c_parent,
		const char*		rd_prefix,
		const char*		rd_name
		);

/** push a CONFIG record (when a diag context is attached) and raise the
 * config status. `rd_msg` is copied before return. */
void acldiag_config(
		h_aclspv_ctx_t		h_ctx,
		aclspv_diag_code_t	c_code,
		const char*		rd_msg,
		aclspv_wrd_t		c_msg_num
		);

/** `acldiag_config` with a prefix/name message. */
void acldiag_configcat(
		h_aclspv_ctx_t		h_ctx,
		aclspv_diag_code_t	c_code,
		const char*		rd_prefix,
		const char*		rd_name
		);

/** push a CONFIG record at `c_cur` when the cursor is non-null; a null
 * cursor falls back to a cursorless record. */
void acldiag_config_cursor(
		h_aclspv_ctx_t		h_ctx,
		CXCursor		c_cur,
		aclspv_diag_code_t	c_code,
		const char*		rd_msg,
		aclspv_wrd_t		c_msg_num
		);

/** `acldiag_config_cursor` with a prefix/name message. */
void acldiag_configcat_cursor(
		h_aclspv_ctx_t		h_ctx,
		CXCursor		c_cur,
		aclspv_diag_code_t	c_code,
		const char*		rd_prefix,
		const char*		rd_name
		);

/** push a REJECT record (when a diag context is attached) and raise the
 * reject status. `rd_msg` is copied before return. */
void acldiag_reject(
		h_aclspv_ctx_t		h_ctx,
		aclspv_diag_code_t	c_code,
		const char*		rd_msg,
		aclspv_wrd_t		c_msg_num
		);

/** push a range-based record. a null range is a failure; the caller chooses
 * a point range when the frontend only gives a location. */
aclspv_diagelm_idx_t acldiag_push_range(
		h_aclspv_diag_t	d,
		CXSourceRange		c_range,
		aclspv_diag_class_t	c_class,
		aclspv_diag_severity_t	c_severity,
		aclspv_diag_code_t	c_code,
		aclspv_diagelm_idx_t	c_parent,
		const char*	rd_msg,
		aclspv_wrd_t	c_msg_num
		);

/** source-origin reject wrappers. the range variants keep the offending
 * source; the plain `acldiag_reject` remains for context/internal records. */
void acldiag_reject_cursor(
		h_aclspv_ctx_t		h_ctx,
		CXCursor		c_cur,
		aclspv_diag_code_t	c_code,
		const char*		rd_msg,
		aclspv_wrd_t		c_msg_num
		);

void acldiag_reject_cursor_point(
		h_aclspv_ctx_t		h_ctx,
		CXCursor		c_cur,
		aclspv_diag_code_t	c_code,
		const char*		rd_msg,
		aclspv_wrd_t		c_msg_num
		);

void acldiag_reject_range(
		h_aclspv_ctx_t		h_ctx,
		CXSourceRange		c_range,
		aclspv_diag_code_t	c_code,
		const char*		rd_msg,
		aclspv_wrd_t		c_msg_num
		);

/** push a REJECT record whose position is the cursor's start location,
 * not its whole extent. useful for a diagnostic about a declaration. */
aclspv_diagelm_idx_t acldiag_push_cursor_point(
		h_aclspv_diag_t	d,
		CXCursor	c_cur,
		aclspv_diag_class_t	c_class,
		aclspv_diag_severity_t	c_severity,
		aclspv_diag_code_t	c_code,
		aclspv_diagelm_idx_t	c_parent,
		const char*	rd_msg,
		aclspv_wrd_t	c_msg_num
		);

/** build an insertion edit at the cursor's start location. the text is
 * borrowed and copied by `aclspv_diag_pushfix`. 1 = failure. */
aclspv_bool_t acldiag_edit_insert_cursor(
		CXCursor			c_cur,
		const char*			rd_text,
		aclspv_wrd_t			c_text_num,
		aclspv_diag_edit_seed_t* ae2f_restrict	wr_edit
		);

/** build a removal edit over the cursor's whole extent. the edit text is
 * empty. the half-open end is clang's inclusive end plus one column.
 * 1 = failure. */
aclspv_bool_t acldiag_edit_remove_cursor(
		CXCursor			c_cur,
		aclspv_diag_edit_seed_t* ae2f_restrict	wr_edit
		);

/** build an insertion edit just after the cursor's extent. used for a
 * declaration suffix such as ` = {0}`. 1 = failure. */
aclspv_bool_t acldiag_edit_insert_cursor_end(
		CXCursor			c_cur,
		const char*			rd_text,
		aclspv_wrd_t			c_text_num,
		aclspv_diag_edit_seed_t* ae2f_restrict	wr_edit
		);

/** build a replacement edit over the cursor's whole extent. the half-open
 * end is clang's inclusive end plus one column. 1 = failure. */
aclspv_bool_t acldiag_edit_replace_cursor(
		CXCursor			c_cur,
		const char*			rd_text,
		aclspv_wrd_t			c_text_num,
		aclspv_diag_edit_seed_t* ae2f_restrict	wr_edit
		);

/** find the first direct child of `c_cur` with `c_kind`. returns a null
 * cursor when absent. */
CXCursor acldiag_find_child(CXCursor c_cur, enum CXCursorKind c_kind);

/** push a REJECT at the cursor start and attach one fix made of `rd_edits`.
 * the same allocation/freeze rules as `acldiag_reject` apply. */
aclspv_diagelm_idx_t acldiag_reject_cursor_fix(
		h_aclspv_ctx_t		h_ctx,
		CXCursor		c_cur,
		aclspv_diag_code_t	c_code,
		const char*		rd_msg,
		aclspv_wrd_t		c_msg_num,
		aclspv_diag_fix_kind_t	c_kind,
		const aclspv_diag_edit_seed_t* ae2f_restrict rd_edits,
		aclspv_wrd_t		c_edit_num
		);

#ifdef __cplusplus
}
#endif

#endif
