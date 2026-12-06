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
typedef short i16;
typedef unsigned u32;
typedef f32 f32x4 __attribute__((ext_vector_type(4)));
typedef i16 i16x4 __attribute__((ext_vector_type(4)));
typedef u32 u32x4 __attribute__((ext_vector_type(4)));
typedef __attribute__((annotate("aclspv_mat_coop(#3, #2)")))
    struct { f32x4 c[4]; } acc_f32;
typedef __attribute__((annotate("aclspv_mat_coop(#3, #0)")))
    struct { i16x4 c[4]; } a_i16;
typedef __attribute__((annotate("aclspv_mat_coop(#3, #2)")))
    struct { i16x4 c[4]; } acc_i16;
typedef __attribute__((annotate("aclspv_mat_coop(#3, #0)")))
    struct { f32x4 c[4]; } a_f32;
acc_f32 aclspv_coopload_acc(const f32* p) __attribute__((overloadable));
void aclspv_coopstore_a(i16* p, a_i16 m) __attribute__((overloadable));
void aclspv_coopstore_f(f32* p, a_f32 m) __attribute__((overloadable));
a_i16 aclspv_matcvrt(acc_f32 m) __attribute__((overloadable));
acc_i16 aclspv_matcvrt(a_i16 m) __attribute__((overloadable));
a_f32 aclspv_matcvrt(acc_i16 m) __attribute__((overloadable));
__attribute__((annotate("aclspv_execmodel(5)")))
__attribute__((annotate("aclspv_wrkgroup_size(1,1,1)")))
void t(
    __attribute__((annotate("aclspv_storage_class(12)"))) f32* in,
    __attribute__((annotate("aclspv_storage_class(12)"))) i16* out,
    __attribute__((annotate("aclspv_storage_class(12)"))) f32* outf
) {
    acc_f32 f;
    a_i16 a;
    acc_i16 s;
    a_f32 af;
    f = aclspv_coopload_acc(in);
    a = aclspv_matcvrt(f);
    aclspv_coopstore_a(out, a);
    s = aclspv_matcvrt(a);
    af = aclspv_matcvrt(s);
    aclspv_coopstore_f(outf, af);
}
