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

#include <aclspv/entrypoint.h>
#include <aclspv/int.h>
#include <aclspv/mat.h>
#include <aclspv/storage_class.h>
#include <aclspv/vec.h>
#include <aclspv/worksize.h>

typedef short __attribute__((ext_vector_type(4))) i16x4;

typedef __mat_coop_a __row_major struct { i16x4 c[4]; } coop_a;
typedef __mat_coop_b __row_major struct { i16x4 c[4]; } coop_b;
typedef __mat_coop_acc __row_major struct { i16x4 c[4]; } coop_acc;

coop_a aclspv_mat_coopload_a(i16* p, unsigned stride) __attribute__((overloadable));
coop_b aclspv_mat_coopload_b(i16* p, unsigned stride) __attribute__((overloadable));
void aclspv_mat_coopstore(i16* p, coop_acc m, unsigned stride) __attribute__((overloadable));

coop_acc aclspv_mat_coop_fma(coop_a a, coop_b b, coop_acc c) __attribute__((overloadable));
coop_acc aclspv_mat_coop_fma(coop_a a, coop_b b, coop_acc c, i32 operand) __attribute__((overloadable));

_GLCompute
__worksize("#1", "#1", "#1")
void t(
    _StorageBuffer i16* in,
    _StorageBuffer i16* out
) {
    coop_a a;
    coop_b b;
    coop_acc c;
    coop_acc r;
    a = aclspv_mat_coopload_a(in, 4);
    b = aclspv_mat_coopload_b(out, 4);
    /* the optional operand is a literal mask word of the instruction: omitted
     * here, and SaturatingAccumulationKHR there. */
    r = aclspv_mat_coop_fma(a, b, c);
    r = aclspv_mat_coop_fma(a, b, c, 16);
    aclspv_mat_coopstore(out, r, 4);
}
