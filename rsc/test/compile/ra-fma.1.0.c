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

/** the shader behind test/compile/ra-fma.1.0.c.
 *
 * `a * b + c` with three runtime operands: nothing folds, so the graph holds
 * an OpFMul and an OpFAdd in the same block and no other user of the product.
 * with ACLSPV_CTX_FLAG0_RA_FORCEFMA set, the pass merges the pair into one
 * OpFmaKHR and kills the multiply.
 *
 * the second entry keeps a second USER of the product (`m` is also added to
 * `d`): the merge must NOT happen there — the multiply has to stay.
 * */
_GLCompute
__worksize("#1", "#1", "#1")
void t_fma(
    _StorageBuffer f32* in,
    _StorageBuffer f32* out
) {
    f32 a = in[0];
    f32 b = in[1];
    f32 c = in[2];

    f32 m = a * b;
    f32 r = m + c;

    out[0] = r;
}

_GLCompute
__worksize("#1", "#1", "#1")
void t_fma_shared(
    _StorageBuffer f32* in,
    _StorageBuffer f32* out
) {
    f32 a = in[0];
    f32 b = in[1];
    f32 c = in[2];
    f32 d = in[3];

    f32 m = a * b;
    f32 r = m + c;
    f32 s = m + d;

    out[0] = r;
    out[1] = s;
}
