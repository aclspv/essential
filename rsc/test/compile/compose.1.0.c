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
 * See the License for the full text, including LLVM Exceptions.
 */

#include <aclspv/entrypoint.h>
#include <aclspv/flt.h>
#include <aclspv/mat.h>
#include <aclspv/storage_class.h>
#include <aclspv/vec.h>
#include <aclspv/worksize.h>

typedef f32 __attribute__((ext_vector_type(2))) f2;
typedef f32 __attribute__((ext_vector_type(3))) f3;
typedef f32 __attribute__((ext_vector_type(4))) f4;

typedef __col_major struct { f4 m_col[4]; } m4;
typedef struct { f4 m_a; f2 m_b; } pair;

/** one name, every shape: the declaration is the user's and the overload
 * picks the argument list. */
__attribute__((overloadable)) f4 aclspv_compose_f32x4(f3 a, f32 b);
__attribute__((overloadable)) f4 aclspv_compose_f32x4(f2 a, f2 b);
__attribute__((overloadable)) f4 aclspv_compose_f32x4(f32 a, f32 b, f32 c, f32 d);
__attribute__((overloadable)) m4 aclspv_compose_m4(f4 a, f4 b, f4 c, f4 d);
__attribute__((overloadable)) pair aclspv_compose_pair(f4 a, f2 b);

_GLCompute
__worksize("#1", "#1", "#1")
void t(
    _Input f4* in,
    _Output f4* out
) {
    f2 lo = __builtin_shufflevector(*in, *in, 0, 1);
    f3 xyz = __builtin_shufflevector(*in, *in, 0, 1, 2);
    f4 a = aclspv_compose_f32x4(xyz, 1.0f);
    f4 b = aclspv_compose_f32x4(lo, lo);
    f4 c = aclspv_compose_f32x4(1.0f, 2.0f, 3.0f, 4.0f);
    m4 m = aclspv_compose_m4(a, b, c, aclspv_compose_f32x4(xyz, 0.0f));
    pair p = aclspv_compose_pair(m.m_col[0], lo);

    *out = a + b + c + m.m_col[1] + p.m_a;
}
