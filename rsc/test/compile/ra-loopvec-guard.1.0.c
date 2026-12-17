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

/* a loop whose TRIP COUNT IS NOT A MULTIPLE OF THE WIDTH: six iterations, four
 * lanes. pass 3 (guard) turns the loop into the guarded vector loop and saves
 * the scalar body; pass 4 (epilogue) builds the scalar remainder loop (two
 * iterations: 4 and 5) after it.
 *
 * the module is checked by spirv-val, which proves the vector loop's merge
 * into the epilogue header and the epilogue's own merge are structurally
 * legal.
 */
_GLCompute
__worksize("#1", "#1", "#1")
void t_vec(
    _StorageBuffer f32* in,
    _StorageBuffer f32* out
) {
    int i;
    for(i = 0; i < 6; ++i) {
        out[i] = in[i] * 2.0f;
    }
}
