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
typedef unsigned int u32;
typedef f32 f32x4 __attribute__((ext_vector_type(4)));
typedef __attribute__((annotate("aclspv_mat_coop(#3, #0)")))
    __attribute__((annotate("aclspv_rowmgr")))
    struct { f32x4 c[4]; } coop_a;
typedef __attribute__((annotate("aclspv_mat_coop(#3, #1)")))
    __attribute__((annotate("aclspv_rowmgr")))
    struct { f32x4 c[4]; } coop_b;
typedef __attribute__((annotate("aclspv_mat_coop(#3, #2)")))
    __attribute__((annotate("aclspv_rowmgr")))
    struct { f32x4 c[4]; } coop_acc;
coop_a aclspv_mat_coopload_a(const f32* p) __attribute__((overloadable));
coop_b aclspv_mat_coopload_b(f32* p) __attribute__((overloadable));
void aclspv_mat_coopstore(f32* p, coop_acc m) __attribute__((overloadable));
coop_acc aclspv_mat_coop_fma(coop_a a, coop_b b, coop_acc c) __attribute__((overloadable));
u32 aclspv_mat_coop_len(coop_acc m) __attribute__((overloadable));
__attribute__((annotate("aclspv_execmodel(5)")))
__attribute__((annotate("aclspv_wrkgroup_size(1,1,1)")))
void t(
    __attribute__((annotate("aclspv_storage_class(12)"))) f32* in,
    __attribute__((annotate("aclspv_storage_class(12)"))) f32* out,
    __attribute__((annotate("aclspv_storage_class(3)"))) u32* n
) {
    coop_a a;
    coop_b b;
    coop_acc c;
    coop_acc r;
    a = aclspv_mat_coopload_a(in);
    b = aclspv_mat_coopload_b(out);
    r = aclspv_mat_coop_fma(a, b, c);
    *n = aclspv_mat_coop_len(r);
    aclspv_mat_coopstore(out, r);
}
