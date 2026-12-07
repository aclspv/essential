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

/**
 * REPRODUCER: two DIFFERENT cooperative matrix types declared in one body
 * make a later ordinary matrix's column subscript report
 *
 *     a cooperative matrix is opaque: it has no columns
 *
 * against the ORDINARY matrix. with one cooperative type, or none, the same
 * subscription compiles. kept as a failing source so the fix has a harness.
 * */

#include <aclspv/entrypoint.h>
#include <aclspv/flt.h>
#include <aclspv/mat.h>
#include <aclspv/storage_class.h>
#include <aclspv/vec.h>

typedef __vec(f32, 4) f4;

typedef __col_major         struct { f4 m_col[4]; } m4x4;
typedef __mat_coop_a        struct { f4 m[4]; } coop_a;
typedef __mat_coop_acc      struct { f4 m[4]; } coop_acc;

_GLCompute
__attribute__((annotate("aclspv_wrkgroup_size(1, 1, 1)")))
void t(
    _StorageBuffer f4* in,
    _StorageBuffer f4* out
) {
    coop_a a;
    coop_acc acc;
    m4x4 plain;

    plain.m_col[0] = in[0];     /* rejected: "a cooperative matrix is opaque" */
    out[1] = plain.m_col[0];

    a.m[0] = in[1];
    acc.m[0] = in[2];
}
