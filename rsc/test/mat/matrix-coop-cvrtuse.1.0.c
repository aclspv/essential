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
    struct { f32x4 c[4]; } coop_acc;
typedef __attribute__((annotate("aclspv_mat_coop(#3, #0)")))
    struct { f32x4 c[4]; } coop_a;
coop_acc aclspv_coopload_acc(const f32* p) __attribute__((overloadable));
coop_a aclspv_coopload_a(const f32* p) __attribute__((overloadable));
void aclspv_coopstore_acc(f32* p, coop_acc m) __attribute__((overloadable));
void aclspv_coopstore_a(f32* p, coop_a m) __attribute__((overloadable));
coop_a aclspv_mat_coop_cvrtuse(coop_acc m) __attribute__((overloadable));
coop_acc aclspv_mat_coop_cvrtuse(coop_a m) __attribute__((overloadable));
coop_a aclspv_mat_coop_cvrtuse_t(coop_acc m)
    __attribute__((overloadable))
    __attribute__((annotate("aclspv_mat_coop_transpose")));
__attribute__((annotate("aclspv_execmodel(5)")))
__attribute__((annotate("aclspv_wrkgroup_size(1,1,1)")))
void t(
    __attribute__((annotate("aclspv_storage_class(12)"))) f32* in,
    __attribute__((annotate("aclspv_storage_class(12)"))) f32* out
) {
    coop_acc a;
    coop_acc c;
    coop_a b;
    a = aclspv_coopload_acc(in);
    b = aclspv_mat_coop_cvrtuse(a);
    aclspv_coopstore_a(out, b);
    b = aclspv_mat_coop_cvrtuse_t(a);
    aclspv_coopstore_a(out, b);
    b = aclspv_coopload_a(in);
    c = aclspv_mat_coop_cvrtuse(b);
    aclspv_coopstore_acc(out, c);
}
