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
#include <aclspv-dev/int.h>
#include <aclspv-dev/storage_class.h>
#include <aclspv-dev/worksize.h>

/** one field of a packed word read back as an fp4 E2M1.
 *
 * four bits are narrower than the smallest scalar c has, so `OpBitcast` has no
 * shape for this: the field is read with `OpBitcastExtractEXT` and only then
 * converted to a type arithmetic can carry. the fp4 value stays in `Function`
 * storage, which is the only place the encoding may be held outside a private
 * variable. */
__attribute__((overloadable)) fp4_e2m1 aclspv_bitcast_extract_f4(u32 base, u32 off);

_GLCompute
__worksize("#1", "#1", "#1")
void t(
	_Input u32* in,
	_Output f32* out
) {
	fp4_e2m1 v = aclspv_bitcast_extract_f4(*in, 4u);

	*out = (f32)v;
}
