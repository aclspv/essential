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

/** byte offset into the diagnostic context's message arena.
 * offset 0 is reserved for the empty string, so a zeroed record holds no
 * message. */
typedef aclspv_wrd_t	aclspv_diag_stroff_t;

/** file table id. 0 means "no file" — a diagnostic that names no source
 * location (a context-level setup failure, for example). real ids start at 1.
 * the id is interned: two diagnostics in the same file carry the same one. */
typedef aclspv_wrd_t	aclspv_diag_file_t;

/** a 1-based line or column, in clang's units. 0 means "unknown".
 * the LSP adapter owns the UTF-16 character conversion; the record keeps the
 * frontend's coordinates so the two never disagree. */
typedef aclspv_wrd_t	aclspv_diag_pos_t;

/** diagnostic id. 0 means "none"; real ids start at 1. */
typedef aclspv_wrd_t	aclspv_diag_id_t;

typedef struct {
	/** message, as a byte offset into the diagnostic context's arena.
	 * the bytes are NUL-terminated; offset 0 is the empty string. */
	aclspv_diag_stroff_t	m_msg;

	/** file table id; 0 = no file */
	aclspv_diag_file_t	m_file;

	/** 1-based; 0 = unknown. a diagnostic with no range sets end = begin. */
	aclspv_diag_pos_t	m_begin_line;
	aclspv_diag_pos_t	m_begin_col;
	aclspv_diag_pos_t	m_end_line;
	aclspv_diag_pos_t	m_end_col;

	aclspv_diag_severity_t	m_severity;
	aclspv_diag_class_t	m_class;

	/** for a NOTE: the diagnostic it explains. 0 = none. */
	aclspv_diag_id_t	m_parent;
	aclspv_diag_id_t	m_id;
	aclspv_diag_code_t	m_code;
} aclspv_diagelm_t;

#endif
