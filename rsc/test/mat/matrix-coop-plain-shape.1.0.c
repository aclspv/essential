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
 * a cooperative matrix and an ORDINARY one of the SAME component and shape, in
 * one body.
 *
 * this used to fail: the type cache matched a matrix by component and shape
 * alone, so `coop_acc` (4x4 f32) and `m4x4` (4x4 f32) shared one type id and
 * the ordinary matrix's column subscript was refused as "a cooperative matrix
 * is opaque". `OpTypeMatrix` and `OpTypeCooperativeMatrixKHR` are different
 * SPIR-V types, and the shape match now says so.
 * */

#include <aclspv/entrypoint.h>
#include <aclspv/flt.h>
#include <aclspv/mat.h>
#include <aclspv/storage_class.h>
#include <aclspv/vec.h>

typedef __vec(f32, 4) f4;

typedef __col_major    struct { f4 m_col[4]; } m4x4;
typedef __mat_coop_a   struct { f4 m[4]; } coop_a;
typedef __mat_coop_acc struct { f4 m[4]; } coop_acc;

coop_a aclspv_coopload_a(const f4* p) __attribute__((overloadable));
coop_acc aclspv_mat_coop_cvrtuse(coop_a m) __attribute__((overloadable));

_GLCompute
__attribute__((annotate("aclspv_wrkgroup_size(1, 1, 1)")))
void t(
    _StorageBuffer f4* in,
    _StorageBuffer f4* out
) {
    coop_a a;
    coop_acc acc;
    m4x4 plain;

    /* the ordinary matrix: subscriptable columns */
    plain.m_col[0] = in[0];
    out[1] = plain.m_col[0];

    /* the cooperative ones: whole objects only */
    a = aclspv_coopload_a(in);
    acc = aclspv_mat_coop_cvrtuse(a);
}
