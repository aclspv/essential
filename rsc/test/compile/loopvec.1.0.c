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

/* the canonical candidate: one induction register, unit stride, a literal bound
 * that four lanes divide exactly, and a body that is element-wise over the
 * induction value. this is the shape pass 2 rewrites.
 */
_GLCompute
__worksize("#1", "#1", "#1")
void t_vec_file(
    _StorageBuffer f32* in,
    _StorageBuffer f32* out
) {
    int i;
    for(i = 0; i < 4; ++i) {
        out[i] = in[i] * 2.0f;
    }
}
