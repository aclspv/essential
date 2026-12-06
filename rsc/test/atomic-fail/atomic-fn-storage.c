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
u32 aclspv_atom_add(u32* p, u32 s, u32 m, u32 v)
    __attribute__((overloadable));
__attribute__((annotate("aclspv_wrkgroup_size(1, 1, 1)")))
__attribute__((annotate("aclspv_execmodel(5)")))
void t(__attribute__((annotate("aclspv_storage_class(4)"))) u32* w) {
    u32 local = 0;
    *w = aclspv_atom_add(&local, 2, 0x108, 1);
}
