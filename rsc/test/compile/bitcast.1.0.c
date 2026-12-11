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
 * See the License for the full text, including LLVM Exceptions.
 */

#include <aclspv/entrypoint.h>
#include <aclspv/flt.h>
#include <aclspv/int.h>
#include <aclspv/storage_class.h>
#include <aclspv/vec.h>
#include <aclspv/worksize.h>

typedef f32 __attribute__((ext_vector_type(2))) f32x2;
typedef f32 __attribute__((ext_vector_type(4))) f32x4;
typedef u32 __attribute__((ext_vector_type(4))) u32x4;

/** one name, every shape: the declaration is the user's and the overload
 * picks the argument list. */
__attribute__((overloadable)) u32 aclspv_bitcast_u32(f32 x);
__attribute__((overloadable)) f32 aclspv_bitcast_f32(u32 x);
__attribute__((overloadable)) u32x4 aclspv_bitcast_u32x4(f32x4 x);
__attribute__((overloadable)) f32x4 aclspv_bitcast_f32x4(u32x4 x);
__attribute__((overloadable)) u64 aclspv_bitcast_u64(f32x2 x);
__attribute__((overloadable)) f32x2 aclspv_bitcast_f32x2(u64 x);

_GLCompute
__worksize("#1", "#1", "#1")
void t(
    _Input f32x4* in,
    _Output f32* out_scalar,
    _Output f32x2* out2,
    _Output f32x4* out4
) {
    f32x2 lo = __builtin_shufflevector(*in, *in, 0, 1);
    u32 s = aclspv_bitcast_u32((*in)[0]);
    f32 back = aclspv_bitcast_f32(s);
    u32x4 iv = aclspv_bitcast_u32x4(*in);
    f32x4 fv = aclspv_bitcast_f32x4(iv);
    u64 w = aclspv_bitcast_u64(lo);
    f32x2 l2 = aclspv_bitcast_f32x2(w);

    *out_scalar = back + l2[0];
    *out2 = l2;
    *out4 = fv + *in;
}
