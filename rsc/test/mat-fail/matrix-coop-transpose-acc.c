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
#include <aclspv/mat.h>
#include <aclspv/storage_class.h>
#include <aclspv/vec.h>
#include <aclspv/worksize.h>

typedef f32 __attribute__((ext_vector_type(4))) f4;
typedef f32 __attribute__((ext_vector_type(3))) f3;

typedef __mat_coop_acc struct { f4 c[4]; } acc4;
typedef __mat_coop_acc struct { f4 c[3]; } acc43;
typedef __mat_coop_a struct { f4 c[4]; } a4;
typedef __mat_coop_a struct { f3 c[4]; } a34;
acc4 aclspv_mat_transpose(acc4 m) __attribute__((overloadable));
_GLCompute
__worksize("#1", "#1", "#1")
void t(
    _StorageBuffer f4* out
) {
    acc4 m;
    acc43 n;
    a4 a;
    a34 b;
    *out = 0.0f;
    m = m;
    n = n;
    a = a;
    b = b;
    m = aclspv_mat_transpose(m);
}
