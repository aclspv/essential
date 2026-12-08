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
 * `aclspv/barrier.h`: the C-dialect barrier surface.
 *
 * the header only DECLARES the two builtins; the compiler recognises the call
 * by spelling and writes the instruction into the block. a barrier is a
 * STATEMENT, not an expression — it has no result.
 *
 * `scope/mem.h` types the two words, and `<spirv/unified1/spirv.h>` names the
 * values: 2 is Workgroup, 0x100 is WorkgroupMemory and 8 is AcquireRelease.
 * */

#include <spirv/unified1/spirv.h>

#include <aclspv/barrier.h>
#include <aclspv/entrypoint.h>
#include <aclspv/int.h>
#include <aclspv/storage_class.h>

_GLCompute
__attribute__((annotate("aclspv_wrkgroup_size(1, 1, 1)")))
void t(
    _Workgroup u32* w,
    _Output u32* out
) {
    u32 v = *w;

    /** OpControlBarrier: the execution scope, then the memory scope, then
     * which memories and which order. both are Workgroup here. */
    aclspv_ctlbar(
            SpvScopeWorkgroup
            , SpvScopeWorkgroup
            , SpvMemorySemanticsAcquireReleaseMask
                | SpvMemorySemanticsWorkgroupMemoryMask);

    *out = v + *w;

    /** OpMemoryBarrier: this invocation's accesses ordered against every
     * access in the scope. */
    aclspv_membar(
            SpvScopeWorkgroup
            , SpvMemorySemanticsAcquireReleaseMask
                | SpvMemorySemanticsWorkgroupMemoryMask);
}
