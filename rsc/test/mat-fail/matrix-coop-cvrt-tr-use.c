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

typedef float f32;
typedef _Float16 f16;
typedef f32 f32x4 __attribute__((ext_vector_type(4)));
typedef f16 f16x4 __attribute__((ext_vector_type(4)));
typedef __attribute__((annotate("aclspv_mat_coop(#3, #2)")))
    struct { f32x4 c[4]; } acc_f32;
typedef __attribute__((annotate("aclspv_mat_coop(#2, #2)")))
    struct { f32x4 c[4]; } acc_wg;
typedef __attribute__((annotate("aclspv_mat_coop(#3, #0)")))
    struct { f16x4 c[4]; } a_f16;
typedef __attribute__((annotate("aclspv_mat_coop(#3, #2)")))
    struct { f16x4 c[4]; } acc_f16;
typedef __attribute__((annotate("aclspv_mat_coop(#3, #0)")))
    struct { f32x4 c[4]; } a_f32;
typedef __attribute__((annotate("aclspv_mat_coop(#3, #0)")))
    struct { f16x4 c[3]; } a_f16_3;
typedef unsigned u32;
typedef int i32;
typedef i32 i32x4 __attribute__((ext_vector_type(4)));
typedef u32 u32x4 __attribute__((ext_vector_type(4)));
typedef __attribute__((annotate("aclspv_mat_coop(#3, #2)")))
    struct { i32x4 c[4]; } acc_i32;
typedef __attribute__((annotate("aclspv_mat_coop(#3, #0)")))
    struct { u32x4 c[4]; } a_u32;
acc_f16 aclspv_matcvrt(a_f32 m)
    __attribute__((overloadable))
    __attribute__((annotate("aclspv_mat_coop_transpose")));
__attribute__((annotate("aclspv_execmodel(5)")))
__attribute__((annotate("aclspv_wrkgroup_size(1,1,1)")))
void t(
    __attribute__((annotate("aclspv_storage_class(12)"))) f32* in,
    __attribute__((annotate("aclspv_storage_class(12)"))) f16* out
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
    q = aclspv_matcvrt(a32);
    *out = 1.0f;
}
