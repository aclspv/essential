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

typedef float f4 __attribute__((ext_vector_type(4)));
typedef __attribute__((annotate("aclspv_mat_coop(&0, #2)")))
    struct { f4 c[4]; } acc_s;
typedef __attribute__((annotate("aclspv_mat_coop(&1, #0)")))
    struct { f4 c[4]; } a_s;
acc_s aclspv_coopload_acc(const f4* p) __attribute__((overloadable));
void aclspv_coopstore_a(f4* p, a_s m) __attribute__((overloadable));
a_s aclspv_mat_coop_cvrtuse(acc_s m) __attribute__((overloadable));
__attribute__((annotate("aclspv_execmodel(5)")))
__attribute__((annotate("aclspv_wrkgroup_size(1,1,1)")))
void t(
    __attribute__((annotate("aclspv_storage_class(12)"))) f4* in,
    __attribute__((annotate("aclspv_storage_class(12)"))) f4* out
) {
    acc_s m;
    a_s a;
    m = aclspv_coopload_acc(in);
    a = aclspv_mat_coop_cvrtuse(m);
    aclspv_coopstore_a(out, a);
}
