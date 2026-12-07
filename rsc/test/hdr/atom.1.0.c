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

/**
 * `aclspv/atom.h`: one macro per atomic instruction.
 *
 * a shader declares only the shapes it calls, and the compiler still lowers
 * each call in place from its spelling.
 *
 * the semantics word is `0x100`: `WorkgroupMemory` alone, which is the Relaxed
 * order. these calls need no ordering, so Relaxed is all they ask for, and it
 * is the one order every one of the thirteen shapes accepts. a non-Relaxed
 * order must also name a storage-class semantics bit or a Vulkan module
 * rejects it.
 * */

#include <aclspv/atom.h>
#include <aclspv/entrypoint.h>
#include <aclspv/storage_class.h>

__aclspv_atom_load(u32, );
__aclspv_atom_store(u32, );
__aclspv_atom_exchange(u32, );
__aclspv_atom_compare_exchange(u32, );
__aclspv_atom_increment(u32, );
__aclspv_atom_decrement(u32, );
__aclspv_atom_add(u32, );
__aclspv_atom_sub(u32, );
__aclspv_atom_min(u32, );
__aclspv_atom_max(u32, );
__aclspv_atom_and(u32, );
__aclspv_atom_or(u32, );
__aclspv_atom_xor(u32, );

_GLCompute
__attribute__((annotate("aclspv_wrkgroup_size(1, 1, 1)")))
void t(
    _Workgroup u32* w
) {
    u32 v = aclspv_atom_load(w, 2, 0x100);
    aclspv_atom_store(w, 2, 0x100, v);

    v = aclspv_atom_exchange(w, 2, 0x100, v);
    v = aclspv_atom_compare_exchange(w, 2, 0x100, 0x100, v, v);

    v = aclspv_atom_increment(w, 2, 0x100);
    v = aclspv_atom_decrement(w, 2, 0x100);

    v = aclspv_atom_add(w, 2, 0x100, v);
    v = aclspv_atom_sub(w, 2, 0x100, v);
    v = aclspv_atom_min(w, 2, 0x100, v);
    v = aclspv_atom_max(w, 2, 0x100, v);
    v = aclspv_atom_and(w, 2, 0x100, v);
    v = aclspv_atom_or(w, 2, 0x100, v);
    v = aclspv_atom_xor(w, 2, 0x100, v);

    *w = v;
}
