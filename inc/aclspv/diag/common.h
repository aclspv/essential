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

#ifndef	aclspv_diag_common_h
#define aclspv_diag_common_h

#include <aclspv/wrd.h>
#include <ae2f/cc/qualifier.h>

/** byte offset into a diagnostic string arena (message or path). */
typedef aclspv_wrd_t	aclspv_diag_stroff_t;

/** a string held in an arena. `m_num` is the byte length without a
 * terminating NUL: the arena does not store one, and `m_num == 0` is the
 * empty string regardless of `m_off`. */
typedef struct {
	aclspv_diag_stroff_t m_off;
	aclspv_wrd_t m_num;
} aclspv_diag_str_t;

typedef struct {
	const char* ae2f_restrict m_p;

	/** excluding null */
	aclspv_wrd_t m_sz;
} aclspv_diag_strview_t;

#endif
