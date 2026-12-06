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
typedef float f32;
typedef double f64;
typedef _Float16 f16;
#define ACQ (2 | 0x100)
#define REL (4 | 0x100)
#define AR (8 | 0x100)
f32 aclspv_atom_load(f32* p, u32 s, u32 m) __attribute__((overloadable));
f64 aclspv_atom_load(f64* p, u32 s, u32 m) __attribute__((overloadable));
void aclspv_atom_store(f32* p, u32 s, u32 m, f32 v) __attribute__((overloadable));
void aclspv_atom_store(f64* p, u32 s, u32 m, f64 v) __attribute__((overloadable));
f32 aclspv_atom_exchange(f32* p, u32 s, u32 m, f32 v) __attribute__((overloadable));
f64 aclspv_atom_exchange(f64* p, u32 s, u32 m, f64 v) __attribute__((overloadable));
f32 aclspv_atom_add(f32* p, u32 s, u32 m, f32 v) __attribute__((overloadable));
f64 aclspv_atom_add(f64* p, u32 s, u32 m, f64 v) __attribute__((overloadable));
f32 aclspv_atom_min(f32* p, u32 s, u32 m, f32 v) __attribute__((overloadable));
f64 aclspv_atom_min(f64* p, u32 s, u32 m, f64 v) __attribute__((overloadable));
f32 aclspv_atom_max(f32* p, u32 s, u32 m, f32 v) __attribute__((overloadable));
f64 aclspv_atom_max(f64* p, u32 s, u32 m, f64 v) __attribute__((overloadable));
f16 aclspv_atom_load(f16* p, u32 s, u32 m) __attribute__((overloadable));
void aclspv_atom_store(f16* p, u32 s, u32 m, f16 v) __attribute__((overloadable));
f16 aclspv_atom_exchange(f16* p, u32 s, u32 m, f16 v) __attribute__((overloadable));
f16 aclspv_atom_add(f16* p, u32 s, u32 m, f16 v) __attribute__((overloadable));
f16 aclspv_atom_min(f16* p, u32 s, u32 m, f16 v) __attribute__((overloadable));
f16 aclspv_atom_max(f16* p, u32 s, u32 m, f16 v) __attribute__((overloadable));
__attribute__((annotate("aclspv_wrkgroup_size(1, 1, 1)")))
__attribute__((annotate("aclspv_execmodel(5)")))
void t_atom_float(
    __attribute__((annotate("aclspv_storage_class(4)"))) f32* wf32,
    __attribute__((annotate("aclspv_storage_class(4)"))) f64* wf64,
    __attribute__((annotate("aclspv_storage_class(4)"))) f16* wf16
) {
    f32 v32 = aclspv_atom_load(wf32, 2, ACQ);
    aclspv_atom_store(wf32, 2, REL, v32);
    f32 x32 = aclspv_atom_exchange(wf32, 2, AR, v32);
    f32 a32 = aclspv_atom_add(wf32, 2, AR, v32);
    f32 mn32 = aclspv_atom_min(wf32, 2, AR, v32);
    f32 mx32 = aclspv_atom_max(wf32, 2, AR, v32);
    f64 v64 = aclspv_atom_load(wf64, 2, ACQ);
    aclspv_atom_store(wf64, 2, REL, v64);
    f64 x64 = aclspv_atom_exchange(wf64, 2, AR, v64);
    f64 a64 = aclspv_atom_add(wf64, 2, AR, v64);
    f64 mn64 = aclspv_atom_min(wf64, 2, AR, v64);
    f64 mx64 = aclspv_atom_max(wf64, 2, AR, v64);
    f16 v16 = aclspv_atom_load(wf16, 2, ACQ);
    aclspv_atom_store(wf16, 2, REL, v16);
    f16 x16 = aclspv_atom_exchange(wf16, 2, AR, v16);
    f16 a16 = aclspv_atom_add(wf16, 2, AR, v16);
    f16 mn16 = aclspv_atom_min(wf16, 2, AR, v16);
    f16 mx16 = aclspv_atom_max(wf16, 2, AR, v16);
    *wf32 = x32 + a32 + mn32 + mx32;
    *wf64 = x64 + a64 + mn64 + mx64;
    *wf16 = x16 + a16 + mn16 + mx16;
}
