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
typedef unsigned u32;
typedef f32 f32x4 __attribute__((ext_vector_type(4)));
typedef __attribute__((annotate("aclspv_mat_coop(#3, #2)")))
    struct { f32x4 c[4]; } coop_acc;
coop_acc aclspv_coopload_acc(const f32* p) __attribute__((overloadable));
void aclspv_coopstore_acc(f32* p, coop_acc m) __attribute__((overloadable));
coop_acc aclspv_mat_coop_reduce(coop_acc m, int mode, f32 (*combine)(f32, f32))
    __attribute__((overloadable));
f32 coop_add(f32 a, f32 b) { return a + b; }
__attribute__((annotate("aclspv_execmodel(5)")))
__attribute__((annotate("aclspv_wrkgroup_size(1,1,1)")))
void t(
    __attribute__((annotate("aclspv_storage_class(12)"))) f32* in,
    __attribute__((annotate("aclspv_storage_class(12)"))) f32* out
) {
    coop_acc m;
    coop_acc r;
    m = aclspv_coopload_acc(in);
    r = aclspv_mat_coop_reduce(m, 1, coop_add);
    in[1] = coop_add(in[0], in[0]);
    aclspv_coopstore_acc(out, r);
    r = aclspv_mat_coop_reduce(m, 3, coop_add);
    aclspv_coopstore_acc(out, r);
}
