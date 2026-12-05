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

#ifndef	aclspv_diag_fix_h
#define aclspv_diag_fix_h

#include "./elm.h"

#include "../bool.h"

/** Fix and edit records are append-only.
 *
 * A diagnostic element does not carry a fix index. A fix names its owner
 * through `m_diag`; a consumer either scans the fix table or builds its own
 * lookup table from it. indices stay valid until the next clear/fini.
 *
 * Edits are append-only too. A fix names a contiguous block with
 * `m_edit_first`/`m_edit_num`; an existing block is never edited, inserted
 * into, or reordered.
 * */

/** index into the append-only fix table. 0xFFFFFFFF is invalid; 0 is the
 * first record. */
typedef aclspv_wrd_t	aclspv_diag_fixidx_t;

#define ACLSPV_DIAG_FIXIDX_NONE \
	((aclspv_diag_fixidx_t)0xFFFFFFFFu)

/** index into the append-only edit table. 0xFFFFFFFF is invalid; 0 is the
 * first record. */
typedef aclspv_wrd_t	aclspv_diag_editidx_t;

/** what kind of source change a fix proposes.
 *
 * the kind is semantic, not a user-facing title: an LSP adapter maps it to
 * its own localized label. a fix kind does not describe what the compiler
 * does with the diagnostic; that remains `aclspv_diag_class_t`. */
typedef aclspv_wrd_t	aclspv_diag_fix_kind_t;

enum ACLSPV_DIAG_FIX_ {
	ACLSPV_DIAG_FIX_NONE = 0,

	/** generic text edit; the edits carry the whole meaning. */
	ACLSPV_DIAG_FIX_TEXT,

	/** insert an annotation at the edit range. */
	ACLSPV_DIAG_FIX_INSERT_ANNOTATION,

	/** replace an existing annotation. */
	ACLSPV_DIAG_FIX_REWRITE_ANNOTATION,

	/** remove an annotation entirely. */
	ACLSPV_DIAG_FIX_REMOVE_ANNOTATION,

	/** add an initializer to a declaration. */
	ACLSPV_DIAG_FIX_INITIALIZE_VALUE,

	/** remove the annotated declaration. */
	ACLSPV_DIAG_FIX_REMOVE_DECL,

	/** remove a function body, leaving its declaration. */
	ACLSPV_DIAG_FIX_REMOVE_BODY
};

/** one source edit.
 *
 * the edit applies to the file named by its owning diagnostic; a fix that
 * spans files is not represented yet.
 *
 * unlike a diagnostic range, the edit range is half-open:
 *
 *     begin <= position < end
 *
 * so `m_begin_* == m_end_*` is an insertion. positions are 1-based, in
 * clang's units; the LSP adapter owns the UTF-16 conversion.
 *
 * `m_text` is `(offset, length)` into the fix string arena and is the text
 * written over the range. `m_num == 0` deletes the range. */
typedef struct {
	aclspv_diag_pos_t	m_begin_line;
	aclspv_diag_pos_t	m_begin_col;
	aclspv_diag_pos_t	m_end_line;
	aclspv_diag_pos_t	m_end_col;

	aclspv_diag_str_t	m_text;
} aclspv_diag_edit_t;

/** push-time form of `aclspv_diag_edit_t`. the text is borrowed for the
 * duration of the push and copied into the fix string arena. */
typedef struct {
	aclspv_diag_pos_t	m_begin_line;
	aclspv_diag_pos_t	m_begin_col;
	aclspv_diag_pos_t	m_end_line;
	aclspv_diag_pos_t	m_end_col;

	aclspv_diag_strview_t	m_text;
} aclspv_diag_edit_seed_t;

/** one fix candidate for a diagnostic.
 *
 * fixes are kept in an append-only table; `m_diag` names the owning
 * diagnostic. multiple fixes for one diagnostic keep their push order.
 *
 * `m_edit_first` and `m_edit_num` name a contiguous block in the edit
 * arena; the edits are non-overlapping and sorted by their begin position.
 *
 * `m_preferred` is the adapter's `isPreferred` flag. it does not mean the
 * fix is guaranteed to compile; the compiler still has to validate the
 * result. */
typedef struct {
	aclspv_diagelm_idx_t	m_diag;
	aclspv_diag_fix_kind_t	m_kind;
	aclspv_bool_t		m_preferred;

	aclspv_diag_editidx_t	m_edit_first;
	aclspv_wrd_t		m_edit_num;
} aclspv_diag_fix_t;

/** push-time form of `aclspv_diag_fix_t`. */
typedef struct {
	aclspv_diag_fix_kind_t	m_kind;
	aclspv_bool_t		m_preferred;
} aclspv_diag_fix_seed_t;

#endif
