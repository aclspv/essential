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

#ifndef	aclspv_diag_path_h
#define aclspv_diag_path_h

#include <aclspv/wrd.h>
#include "./common.h"

/**
 * path table index. 0xFFFFFFFF is invalid; 0 names the first path.
 * the table is append-only and unique: a path already present is reused, so
 * two diagnostics in the same file carry the same index.
 * */
typedef aclspv_wrd_t	aclspv_diag_pathidx_t;

/** a path entry. `m_name` points into the path arena. */
typedef struct {
	aclspv_diag_str_t	m_name;
} aclspv_diag_path_t;

#endif
