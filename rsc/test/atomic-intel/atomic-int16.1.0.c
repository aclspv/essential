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
typedef unsigned short u16;
typedef short i16;
u16 aclspv_atom_load(u16* p, u32 s, u32 m) __attribute__((overloadable));
void aclspv_atom_store(u16* p, u32 s, u32 m, u16 v) __attribute__((overloadable));
u16 aclspv_atom_exchange(u16* p, u32 s, u32 m, u16 v) __attribute__((overloadable));
u16 aclspv_atom_compare_exchange(u16* p, u32 s, u32 me, u32 mu, u16 v, u16 c)
    __attribute__((overloadable));
u16 aclspv_atom_add(u16* p, u32 s, u32 m, u16 v) __attribute__((overloadable));
u16 aclspv_atom_min(u16* p, u32 s, u32 m, u16 v) __attribute__((overloadable));
i16 aclspv_atom_max(i16* p, u32 s, u32 m, i16 v) __attribute__((overloadable));
__attribute__((annotate("aclspv_wrkgroup_size(1, 1, 1)")))
__attribute__((annotate("aclspv_execmodel(5)")))
void t(
    __attribute__((annotate("aclspv_storage_class(4)"))) u16* w,
    __attribute__((annotate("aclspv_storage_class(4)"))) i16* wi
) {
    u16 v = aclspv_atom_load(w, 2, 0x102);
    aclspv_atom_store(w, 2, 0x104, v);
    u16 x = aclspv_atom_exchange(w, 2, 0x108, v);
    u16 c = aclspv_atom_compare_exchange(w, 2, 0x108, 0x102, v, x);
    u16 a = aclspv_atom_add(w, 2, 0x108, v);
    u16 mn = aclspv_atom_min(w, 2, 0x108, v);
    i16 mx = aclspv_atom_max(wi, 2, 0x108, (i16)v);
    *w = c + a + mn + (u16)mx;
}
