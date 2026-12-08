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
#include <aclspv/flt.h>
#include <aclspv/int.h>
#include <aclspv/mat.h>
#include <aclspv/storage_class.h>
#include <aclspv/vec.h>
#include <aclspv/worksize.h>

typedef f32 __attribute__((ext_vector_type(2))) f32x2;
typedef i32 __attribute__((ext_vector_type(2))) i32x2;

typedef f32 __attribute__((ext_vector_type(4))) f32x4;

typedef __mat_coop_acc struct { f32x4 c[4]; } coop_acc;
typedef __col_major struct { f32x4 c[4]; } mat4;
_GLCompute
__worksize("#1", "#1", "#1")
i32x2 aclspv_mat_coop_get_coord(coop_acc m, i32 i) __attribute__((overloadable));
void t(
    _StorageBuffer f32* in,
    _StorageBuffer i32* out
) {
    coop_acc m;
    mat4 p;
    f32x2 cf;
    i32x2 ci;
    i32 i;
    m = m;
    p = p;
    i = i;
    cf = cf;
    ci = ci;
    *in = 0.0f;
    *out = 0;
    ci = aclspv_mat_coop_get_coord(m, *in);
    *out = ci[0];
}
