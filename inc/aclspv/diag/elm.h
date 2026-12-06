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

#ifndef	aclspv_diag_elm_h
#define aclspv_diag_elm_h

#include "./severity.h"
#include "./class.h"
#include "./code.h"
#include "./path.h"

#include "./common.h"

/** a 1-based line or column, in clang's units. 0 means "unknown".
 * the LSP adapter owns the UTF-16 character conversion; the record keeps the
 * frontend's coordinates so the two never disagree. */
typedef aclspv_wrd_t	aclspv_diag_pos_t;

/** diagnostic record index. 0xFFFFFFFF is invalid; 0 is the first record. */
typedef aclspv_wrd_t	aclspv_diagelm_idx_t;

/** a diagnostic record is append-only and immutable once pushed.
 *
 * it deliberately carries no fix list. fixes and edits live in separate
 * append-only tables and name this record by index; see `diag/fix.h`.
 */

typedef struct {
	/** message, as `(offset, length)` into the message arena. the arena is
	 * not NUL-terminated; `m_num == 0` is the empty string. */
	aclspv_diag_str_t	m_msg;

	/** path table index. 0xFFFFFFFF is invalid; 0 names the first path. */
	aclspv_diag_pathidx_t	m_file;

	/** 1-based; 0 = unknown. `m_end_*` is clang's range end, i.e. the last
	 * character is inclusive; the LSP adapter converts it to an exclusive
	 * range. a diagnostic with no range sets end = begin. */
	aclspv_diag_pos_t	m_begin_line;
	aclspv_diag_pos_t	m_begin_col;
	aclspv_diag_pos_t	m_end_line;
	aclspv_diag_pos_t	m_end_col;

	aclspv_diag_severity_t	m_severity;
	aclspv_diag_class_t	m_class;

	/** for a NOTE: the index of the diagnostic it explains. 0xFFFFFFFF =
	 * none; it must be less than this record's own index. */
	aclspv_diagelm_idx_t	m_parent;
	aclspv_diag_code_t	m_code;
} aclspv_diagelm_t;

/**
 * aclspv_diag_str_t is ignored.
 * */
typedef aclspv_diagelm_t aclspv_diagelm_seed_t;

#endif
