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
#include <aclspv/mat.h>
#include <aclspv/storage_class.h>
#include <aclspv/vec.h>
#include <aclspv/worksize.h>

typedef f32 __attribute__((ext_vector_type(4))) f32x4;
typedef f16 __attribute__((ext_vector_type(4))) f16x4;
typedef i32 __attribute__((ext_vector_type(4))) i32x4;
typedef u32 __attribute__((ext_vector_type(4))) u32x4;

typedef __mat_coop_acc struct { f32x4 c[4]; } acc_f32;
typedef __mat_coop("#2", "#2") struct { f32x4 c[4]; } acc_wg;
typedef __mat_coop_a struct { f16x4 c[4]; } a_f16;
typedef __mat_coop_acc struct { f16x4 c[4]; } acc_f16;
typedef __mat_coop_a struct { f32x4 c[4]; } a_f32;
typedef __mat_coop_a struct { f16x4 c[3]; } a_f16_3;
typedef __mat_coop_acc struct { i32x4 c[4]; } acc_i32;
typedef __mat_coop_a struct { u32x4 c[4]; } a_u32;
a_u32 aclspv_matcvrt(acc_i32 m)
    __attribute__((overloadable))
    __mat_coop_transpose;
_GLCompute
__worksize("#1", "#1", "#1")
void t(
    _StorageBuffer f32* in,
    _StorageBuffer f16* out
) {
    acc_f32 m;
    acc_wg w;
    a_f16 a;
    a_f16_3 a3;
    acc_f16 q;
    a_f32 a32;
    acc_f32 r;
    acc_i32 mi;
    a_u32 au;
    *in = 0.0f;
    *out = (f16)0.0f;
    m = m;
    w = w;
    a = a;
    a3 = a3;
    q = q;
    a32 = a32;
    r = r;
    mi = mi;
    au = au;
    au = aclspv_matcvrt(mi);
    *out = 1.0f;
}
