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

typedef i32 __attribute__((ext_vector_type(4))) i32x4;
typedef u32 __attribute__((ext_vector_type(4))) u32x4;

typedef __mat_coop_acc struct { i32x4 c[4]; } acc_i32;
typedef __mat_coop_a struct { u32x4 c[4]; } a_u32;
acc_i32 aclspv_coopload_acc(const i32* p) __attribute__((overloadable));
a_u32 aclspv_coopload_a(const u32* p) __attribute__((overloadable));
void aclspv_coopstore_a(u32* p, a_u32 m) __attribute__((overloadable));
void aclspv_coopstore_acc(i32* p, acc_i32 m) __attribute__((overloadable));
acc_i32 aclspv_mat_coop_cvrtuse(a_u32 m) __attribute__((overloadable));
a_u32 aclspv_mat_coop_cvrtuse(acc_i32 m) __attribute__((overloadable));
_GLCompute
__worksize("#1", "#1", "#1")
void t(
    _StorageBuffer i32* in,
    _StorageBuffer u32* out
) {
    acc_i32 r;
    a_u32 a;
    a = aclspv_coopload_a(out);
    r = aclspv_mat_coop_cvrtuse(a);
    aclspv_coopstore_acc(in, r);
    a = aclspv_mat_coop_cvrtuse(r);
    aclspv_coopstore_a(out, a);
}
