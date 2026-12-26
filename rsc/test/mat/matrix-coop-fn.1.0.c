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
#include <aclspv-dev/flt.h>
#include <aclspv-dev/mat.h>
#include <aclspv-dev/storage_class.h>
#include <aclspv-dev/vec.h>
#include <aclspv-dev/worksize.h>

typedef f32 __attribute__((ext_vector_type(4))) f4;

typedef __mat_coop_acc struct { f4 c[4]; } cacc;
cacc aclspv_coopload_acc(const f4* p) __attribute__((overloadable));
void aclspv_coopstore_acc(f4* p, cacc m) __attribute__((overloadable));
cacc twice(cacc m) { return m; }
_GLCompute
__worksize("#1", "#1", "#1")
void t(
	_StorageBuffer f4* in,
	_StorageBuffer f4* out
) {
	cacc m;
	m = aclspv_coopload_acc(in);
	m = twice(m);
	aclspv_coopstore_acc(out, m);
}
