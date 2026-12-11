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

#include <aclspv/entrypoint.h>
#include <aclspv/flt.h>
#include <aclspv/int.h>
#include <aclspv/storage_class.h>
#include <aclspv/vec.h>
#include <aclspv/worksize.h>

typedef u32 __attribute__((ext_vector_type(4))) u32x4;
typedef u8 __attribute__((ext_vector_type(4))) u8x4;

/** one name, every shape: the declaration is the user's and the overload
 * picks the argument list. a c declaration cannot select by RESULT type, so a
 * distinct suffix carries each result shape. */
__attribute__((overloadable)) u8 aclspv_bitcast_extract_u8(u32 base, u32 off);
__attribute__((overloadable)) u8x4 aclspv_bitcast_extract_u8x4(u32x4 base, u32 off);
__attribute__((overloadable)) f16 aclspv_bitcast_extract_f16(u32 base, u32 off);

/** every shape `OpBitcastExtractEXT` admits here: a narrower component out of
 * a wider one, at a literal offset, per component.
 *
 * `aclspv_bitcast_extract` also carries the `aclspv_bitcast` prefix, so this
 * shader pins the lane ORDER as well: a module that lowered these calls with
 * `OpBitcast` would have refused them for their operand count. */
_GLCompute
__worksize("#1", "#1", "#1")
void t(
    _Input u32x4* in,
    _Output u8* out_scalar,
    _Output u8x4* out4,
    _Output f16* out_f16
) {
    u8 s = aclspv_bitcast_extract_u8((*in)[1], 24u);
    u8x4 v = aclspv_bitcast_extract_u8x4(*in, 8u);
    f16 h = aclspv_bitcast_extract_f16((*in)[2], 16u);

    *out_scalar = s;
    *out4 = v;
    *out_f16 = h;
}
