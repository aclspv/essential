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

typedef int i32;
typedef unsigned u32;
typedef i32 i32x4 __attribute__((ext_vector_type(4)));
typedef u32 u32x4 __attribute__((ext_vector_type(4)));
typedef __attribute__((annotate("aclspv_mat_coop(#3, #2)")))
    struct { i32x4 c[4]; } acc_i32;
typedef __attribute__((annotate("aclspv_mat_coop(#3, #2)")))
    struct { u32x4 c[4]; } acc_u32;
acc_i32 aclspv_coopload_acc(const i32* p) __attribute__((overloadable));
void aclspv_coopstore_u(u32* p, acc_u32 m) __attribute__((overloadable));
acc_u32 aclspv_matcvrt(acc_i32 m) __attribute__((overloadable));
__attribute__((annotate("aclspv_execmodel(5)")))
__attribute__((annotate("aclspv_wrkgroup_size(1,1,1)")))
void t(
    __attribute__((annotate("aclspv_storage_class(12)"))) i32* in,
    __attribute__((annotate("aclspv_storage_class(12)"))) u32* out
) {
    acc_i32 m;
    acc_u32 u;
    m = aclspv_coopload_acc(in);
    u = aclspv_matcvrt(m);
    aclspv_coopstore_u(out, u);
}
