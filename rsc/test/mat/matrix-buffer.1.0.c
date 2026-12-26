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

#include <aclspv-dev/entrypoint.h>
#include <aclspv-dev/flt.h>
#include <aclspv-dev/mat.h>
#include <aclspv-dev/storage_class.h>
#include <aclspv-dev/vec.h>
#include <aclspv-dev/worksize.h>

typedef f32 __attribute__((ext_vector_type(4))) f4;

typedef __col_major struct { f4 m_col[4]; } mat_col;
typedef __row_major struct { f4 m_row[4]; } mat_row;
struct buf_col { mat_col m; };
struct buf_row { mat_row m; };
_GLCompute
__worksize("#1", "#1", "#1")
void t(
	_StorageBuffer struct buf_row* r,
	_StorageBuffer struct buf_col* c,
	_Output f4* out
) {
	*out = r->m.m_row[0] + c->m.m_col[1];
}
