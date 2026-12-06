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

typedef unsigned int u32;
typedef __attribute__((annotate("aclspv_nbar"))) void* aclspv_nbar;
aclspv_nbar aclspv_nbar_init(u32 n);
void aclspv_nmembar(aclspv_nbar bar, u32 m, u32 s);
__attribute__((annotate("aclspv_wrkgroup_size(1, 1, 1)")))
__attribute__((annotate("aclspv_execmodel(5)")))
void t_nbar(
    __attribute__((annotate("aclspv_storage_class(3)"))) u32* out
) {
    u32 n = *out;
    aclspv_nbar b = aclspv_nbar_init(n);
    aclspv_nmembar(b, 2, 264);
    aclspv_nmembar(aclspv_nbar_init(n), 2, 264);
    *out = n;
}
