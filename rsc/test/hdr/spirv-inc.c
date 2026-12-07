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
 * a shader reaches the BUILD's generated SPIR-V headers through the include
 * path, and spells an atomic's scope and memory semantics with them rather
 * than with bare numbers.
 *
 * Relaxed needs no storage-class bit; AcquireRelease does, so both are named.
 * */

#include <spirv/unified1/spirv.h>

#include <aclspv/atom.h>
#include <aclspv/entrypoint.h>
#include <aclspv/int.h>
#include <aclspv/storage_class.h>

__aclspv_atom_add(u32, );
__aclspv_atom_load(u32, );

_GLCompute
__attribute__((annotate("aclspv_wrkgroup_size(1, 1, 1)")))
void t(
    _Workgroup u32* w
) {
    u32 v = aclspv_atom_load(w
            , SpvScopeWorkgroup
            , SpvMemorySemanticsWorkgroupMemoryMask);

    *w = aclspv_atom_add(w
            , SpvScopeWorkgroup
            , SpvMemorySemanticsAcquireReleaseMask
                | SpvMemorySemanticsWorkgroupMemoryMask
            , v);
}
