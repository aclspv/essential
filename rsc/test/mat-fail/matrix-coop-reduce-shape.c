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
typedef f32 f32x4 __attribute__((ext_vector_type(4)));
typedef __attribute__((annotate("aclspv_mat_coop(#3, #2)")))
    struct { f32x4 c[4]; } acc4;
typedef float f32x3 __attribute__((ext_vector_type(3)));
typedef __attribute__((annotate("aclspv_mat_coop(#3, #2)")))
    struct { f32x4 c[3]; } acc3;
typedef __attribute__((annotate("aclspv_mat_coop(#3, #2)")))
    struct { f32x3 c[4]; } acc_r3;
typedef __attribute__((annotate("aclspv_mat_coop(#3, #0)")))
    struct { f32x4 c[4]; } a4;
f32 add2(f32 a, f32 b) { return a + b; }
f32 add3(f32 a, f32 b, f32 c) { return a + b + c; }
__attribute__((annotate("aclspv_execmodel(5)")))
__attribute__((annotate("aclspv_wrkgroup_size(1,1,1)")))
void t(
    __attribute__((annotate("aclspv_storage_class(12)"))) f32* in,
    __attribute__((annotate("aclspv_storage_class(12)"))) f32* out
) {
    acc4 m;
    acc3 n;
    acc4 r;
    acc_r3 r3;
    a4 p;
    *in = 0.0f;
    *out = 0.0f;
    m = m;
    n = n;
    p = p;
    r = r;
    r3 = r3;
acc_r3 aclspv_mat_coop_reduce(acc4 m, int mode, f32 (*c)(f32, f32)) __attribute__((overloadable));
    r3 = aclspv_mat_coop_reduce(m, 1, add2);
    *out = 1.0f;
    r3 = r3;
}
