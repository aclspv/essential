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
#include <aclspv-dev/int.h>
#include <aclspv-dev/storage_class.h>
#include <aclspv-dev/vec.h>
#include <aclspv-dev/worksize.h>

typedef u8 __attribute__((ext_vector_type(4))) u8x4;

/** a bit-field extract whose result has a different COMPONENT COUNT than its
 * base.
 *
 * `OpBitcastExtractEXT` works per component — one field per component of
 * `Base` — so a scalar base cannot produce a four-component result. the call
 * is rejected before any instruction is emitted.
 * */
__attribute__((overloadable)) u8x4 aclspv_bitcast_extract_bad(u32 base, u32 off);

_GLCompute
__worksize("#1", "#1", "#1")
void t(
	_Input u32* in,
	_Output u8x4* out
) {
	*out = aclspv_bitcast_extract_bad(*in, 0u);
}
