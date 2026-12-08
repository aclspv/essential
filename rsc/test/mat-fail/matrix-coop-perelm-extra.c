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

typedef f32 __attribute__((ext_vector_type(3))) f32x3;

typedef f32 __attribute__((ext_vector_type(4))) f32x4;
typedef i32 __attribute__((ext_vector_type(2))) i32x2;

typedef __mat_coop_acc struct { f32x4 c[4]; } coop_acc;
typedef __mat_coop_acc struct { f32x3 c[4]; } coop_acc3;
f32 ok(i32 r, i32 c, f32 v) { return v; }
f32 bad_ret(i32 r, i32 c, f32 v) { return v; }
f32 bad_row(f32 r, i32 c, f32 v) { return v; }
f32 bad_elem(i32 r, i32 c, i32 v) { return 0.0f; }
f32 extra(i32 r, i32 c, f32 v, f32 w) { return v + w; }
_GLCompute
__worksize("#1", "#1", "#1")
void t(
    _StorageBuffer f32* in,
    _StorageBuffer f32* out
) {
    coop_acc m;
    coop_acc r;
    coop_acc3 r3;
    *in = 0.0f;
    *out = 0.0f;
    m = m;
    r = r;
    r3 = r3;
coop_acc aclspv_mat_coop_perelm(coop_acc m, f32 (*f)(i32, i32, f32, f32)) __attribute__((overloadable));
    r = aclspv_mat_coop_perelm(m, extra);
    r = r;
}
