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
typedef int i32;
typedef unsigned long u64;
typedef long i64;
#define ACQ (2 | 0x100)
#define REL (4 | 0x100)
#define AR (8 | 0x100)
u32 aclspv_atom_load(u32* p, u32 s, u32 m) __attribute__((overloadable));
u64 aclspv_atom_load(u64* p, u32 s, u32 m) __attribute__((overloadable));
void aclspv_atom_store(u32* p, u32 s, u32 m, u32 v) __attribute__((overloadable));
void aclspv_atom_store(u64* p, u32 s, u32 m, u64 v) __attribute__((overloadable));
u32 aclspv_atom_exchange(u32* p, u32 s, u32 m, u32 v) __attribute__((overloadable));
u32 aclspv_atom_compare_exchange(u32* p, u32 s, u32 me, u32 mu, u32 v, u32 c) __attribute__((overloadable));
u32 aclspv_atom_increment(u32* p, u32 s, u32 m) __attribute__((overloadable));
u32 aclspv_atom_decrement(u32* p, u32 s, u32 m) __attribute__((overloadable));
u32 aclspv_atom_add(u32* p, u32 s, u32 m, u32 v) __attribute__((overloadable));
u64 aclspv_atom_add(u64* p, u32 s, u32 m, u64 v) __attribute__((overloadable));
u32 aclspv_atom_sub(u32* p, u32 s, u32 m, u32 v) __attribute__((overloadable));
u32 aclspv_atom_min(u32* p, u32 s, u32 m, u32 v) __attribute__((overloadable));
i32 aclspv_atom_min(i32* p, u32 s, u32 m, i32 v) __attribute__((overloadable));
i64 aclspv_atom_min(i64* p, u32 s, u32 m, i64 v) __attribute__((overloadable));
u64 aclspv_atom_min(u64* p, u32 s, u32 m, u64 v) __attribute__((overloadable));
u32 aclspv_atom_max(u32* p, u32 s, u32 m, u32 v) __attribute__((overloadable));
i32 aclspv_atom_max(i32* p, u32 s, u32 m, i32 v) __attribute__((overloadable));
i64 aclspv_atom_max(i64* p, u32 s, u32 m, i64 v) __attribute__((overloadable));
u64 aclspv_atom_max(u64* p, u32 s, u32 m, u64 v) __attribute__((overloadable));
u64 aclspv_atom_compare_exchange(u64* p, u32 s, u32 me, u32 mu, u64 v, u64 c) __attribute__((overloadable));
u32 aclspv_atom_and(u32* p, u32 s, u32 m, u32 v) __attribute__((overloadable));
u32 aclspv_atom_or(u32* p, u32 s, u32 m, u32 v) __attribute__((overloadable));
u32 aclspv_atom_xor(u32* p, u32 s, u32 m, u32 v) __attribute__((overloadable));
__attribute__((annotate("aclspv_wrkgroup_size(1, 1, 1)")))
__attribute__((annotate("aclspv_execmodel(5)")))
void t_atom_int(
    __attribute__((annotate("aclspv_storage_class(4)"))) u32* w32,
    __attribute__((annotate("aclspv_storage_class(4)"))) u64* w64,
    __attribute__((annotate("aclspv_storage_class(4)"))) i32* wi32,
    __attribute__((annotate("aclspv_storage_class(4)"))) i64* wi64
) {
    u32 v32 = aclspv_atom_load(w32, 2, ACQ);
    aclspv_atom_store(w32, 2, REL, v32);
    u32 x32 = aclspv_atom_exchange(w32, 2, AR, v32);
    u32 c32 = aclspv_atom_compare_exchange(w32, 2, AR, ACQ, v32, x32);
    u32 in32 = aclspv_atom_increment(w32, 2, AR);
    u32 de32 = aclspv_atom_decrement(w32, 2, AR);
    u32 ad32 = aclspv_atom_add(w32, 2, AR, v32);
    u32 su32 = aclspv_atom_sub(w32, 2, AR, v32);
    u32 umn32 = aclspv_atom_min(w32, 2, AR, v32);
    u32 umx32 = aclspv_atom_max(w32, 2, AR, v32);
    u32 an32 = aclspv_atom_and(w32, 2, AR, v32);
    u32 or32 = aclspv_atom_or(w32, 2, AR, v32);
    u32 xo32 = aclspv_atom_xor(w32, 2, AR, v32);
    i32 smn32 = aclspv_atom_min(wi32, 2, AR, v32);
    i32 smx32 = aclspv_atom_max(wi32, 2, AR, v32);
    u64 v64 = aclspv_atom_load(w64, 2, ACQ);
    aclspv_atom_store(w64, 2, REL, v64);
    u64 ad64 = aclspv_atom_add(w64, 2, AR, v64);
    i64 smn64 = aclspv_atom_min(wi64, 2, AR, v64);
    u64 cmn64 = aclspv_atom_min(w64, 2, AR, v64);
    i64 smx64 = aclspv_atom_max(wi64, 2, AR, v64);
    u64 cmx64 = aclspv_atom_max(w64, 2, AR, v64);
    u64 cc64 = aclspv_atom_compare_exchange(w64, 2, AR, ACQ, v64, ad64);
    aclspv_atom_add(w32, 2, AR, v32);
    aclspv_atom_add(w32, 2, AR, v32);
    *w32 = c32 + in32 + de32 + ad32 + su32 + umn32 + umx32;
    *w32 = *w32 + an32 + or32 + xo32 + (u32)smn32 + (u32)smx32;
    *w64 = ad64 + cmn64 + cmx64 + cc64 + (u64)smn64 + (u64)smx64;
}
