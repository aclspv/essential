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

#include <aclspv-dev/entrypoint.h>
#include <aclspv-dev/int.h>
#include <aclspv-dev/mat.h>
#include <aclspv-dev/storage_class.h>
#include <aclspv-dev/vec.h>
#include <aclspv-dev/worksize.h>

typedef u32 __attribute__((ext_vector_type(4))) u32x4;
typedef i16 __attribute__((ext_vector_type(4))) i16x4;

typedef __mat_coop_acc struct { u32x4 c[4]; } acc_u32;
typedef __mat_coop_a struct { i16x4 c[4]; } a_i16;
acc_u32 aclspv_coopload_acc(const u32* p) __attribute__((overloadable));
void aclspv_coopstore_a(i16* p, a_i16 m) __attribute__((overloadable));
a_i16 aclspv_matcvrt(acc_u32 m) __attribute__((overloadable));
_GLCompute
__worksize("#1", "#1", "#1")
void t(
	_StorageBuffer u32* in,
	_StorageBuffer i16* out
) {
	acc_u32 m;
	a_i16 a;
	m = aclspv_coopload_acc(in);
	a = aclspv_matcvrt(m);
	aclspv_coopstore_a(out, a);
}
