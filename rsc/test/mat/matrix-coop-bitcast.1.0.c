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

#include <aclspv-dev/entrypoint.h>
#include <aclspv-dev/int.h>
#include <aclspv-dev/mat.h>
#include <aclspv-dev/storage_class.h>
#include <aclspv-dev/vec.h>
#include <aclspv-dev/worksize.h>

typedef i32 __attribute__((ext_vector_type(4))) i32x4;
typedef u32 __attribute__((ext_vector_type(4))) u32x4;

typedef __mat_coop_acc struct { i32x4 c[4]; } acc_i32;
typedef __mat_coop_acc struct { u32x4 c[4]; } acc_u32;

acc_i32 aclspv_coopload_acc(const i32* p) __attribute__((overloadable));
void aclspv_coopstore_u(u32* p, acc_u32 m) __attribute__((overloadable));

/** a cooperative matrix keeps its scope, shape and use; only the component's
 * signedness moves, so the same bits are re-typed. */
__attribute__((overloadable)) acc_u32 aclspv_bitcast_acc(acc_i32 m);

_GLCompute
__worksize("#1", "#1", "#1")
void t(
	_StorageBuffer i32* in,
	_StorageBuffer u32* out
) {
	acc_i32 m;
	acc_u32 u;

	m = aclspv_coopload_acc(in);
	u = aclspv_bitcast_acc(m);
	aclspv_coopstore_u(out, u);
}
