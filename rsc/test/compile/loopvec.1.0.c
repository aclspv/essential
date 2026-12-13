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

/* the shapes test/util/loopvec.c checks the analysis against.
 *
 * t_vec_file: the canonical candidate. one induction register, unit stride,
 * a literal bound, and a body that is element-wise over the induction value.
 *
 * t_vec_plain: a loop whose body touches no array at all. it has a sound
 * induction variable and nothing else, so it must be REFUSED — a stage that
 * widened it would have nothing to widen.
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

_GLCompute
__worksize("#1", "#1", "#1")
void t_vec_plain(
    _StorageBuffer i32* io
) {
    int i;
    i32 k;
    k = 0;
    for(i = 0; i < 4; ++i) {
        k = k + 1;
    }
    io[0] = k;
}
