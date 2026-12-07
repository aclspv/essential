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
 * `aclspv/mat.h`: the matrix marker names.
 *
 * an ordinary matrix carries only its major order; a cooperative matrix
 * carries its scope and use, each with its `#` / `&` marker. the driver checks
 * that the ordinary ones stay an `OpTypeMatrix` and the cooperative ones become
 * `OpTypeCooperativeMatrixKHR`.
 *
 * the two families live in separate bodies: two DIFFERENT cooperative types in
 * one body make an ordinary matrix's column subscript fail — see
 * test/mat-fail/matrix-coop-then-plain.c.
 * */

#include <aclspv/entrypoint.h>
#include <aclspv/flt.h>
#include <aclspv/mat.h>
#include <aclspv/storage_class.h>
#include <aclspv/vec.h>

typedef __vec(f32, 4) f4;

typedef __col_major struct { f4 m_col[4]; } m4x4;
typedef __row_major struct { f4 m_row[4]; } m4x4r;

typedef __mat_coop_a struct { f4 m[4]; } coop_a;
typedef __mat_coop_acc struct { f4 m[4]; } coop_acc;

coop_acc aclspv_coopload_acc(const f4* p) __attribute__((overloadable));
coop_a aclspv_coopload_a(const f4* p) __attribute__((overloadable));
void aclspv_coopstore_a(f4* p, coop_a m) __attribute__((overloadable));

/* `__mat_coop_transpose` decorates the CONVERSION, not the storage: it is the
 * cooperative matrix's only transpose. the ordinary transpose is the
 * `aclspv_mat_transpose` builtin, which is a call. */
coop_a aclspv_mat_coop_cvrtuse_t(coop_acc m)
    __attribute__((overloadable))
    __mat_coop_transpose;

__attribute__((annotate("aclspv_wrkgroup_size(1, 1, 1)")))
_GLCompute
void t(
    _StorageBuffer f4* in,
    _StorageBuffer f4* out
) {
    m4x4 plain;
    m4x4r plain_r;

    plain.m_col[0] = in[0];
    plain_r.m_row[1] = in[1];
    out[1] = plain.m_col[0] + plain_r.m_row[1][0];
}

__attribute__((annotate("aclspv_wrkgroup_size(1, 1, 1)")))
_GLCompute
void u(
    _StorageBuffer f4* in,
    _StorageBuffer f4* out
) {
    coop_acc acc;
    coop_a a;

    acc = aclspv_coopload_acc(in);
    a = aclspv_coopload_a(in);
    a = aclspv_mat_coop_cvrtuse_t(acc);
    aclspv_coopstore_a(out, a);
}
