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
 * See the LICENSE file, including LLVM Exceptions.
 */

#include <aclspv/entrypoint.h>
#include <aclspv/flt.h>
#include <aclspv/int.h>
#include <aclspv/storage_class.h>
#include <aclspv/worksize.h>

/* a canonical vectorisable loop: one induction register, unit stride, and a
 * literal trip count that four lanes divide exactly.
 *
 * pass 2 (ACLSPV_CTX_FLAG0_RA_LOOPVEC) rewrites it into ONE vector iteration:
 * a descriptor alias typed `vec4[]` over the same set/binding, the index `i/4`
 * for both address chains, and a `vec4` load / multiply / store. the module is
 * checked by spirv-val, which is what proves the alias, the binding overlap and
 * the vector opcodes are all legal.
 */
_GLCompute
__worksize("#1", "#1", "#1")
void t_vec(
    _StorageBuffer f32* in,
    _StorageBuffer f32* out
) {
    int i;
    for(i = 0; i < 4; ++i) {
        out[i] = in[i] * 2.0f;
    }
}
