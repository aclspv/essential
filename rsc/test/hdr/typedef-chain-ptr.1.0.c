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
 * a storage class on a POINTER TYPEDEF, two layers deep.
 *
 * the marker belongs to the pointer's type, and the parameter names only the
 * outer wrapper. both the type layer and the entry-point argument reader walk
 * the typedef chain, so the argument is a `StorageBuffer` rather than falling
 * back to `PushConstant`.
 *
 * Requirement: the pointee is a scalar here, so a PushConstant reading would be
 * refused outright — that is what makes this a real check, not just a shape.
 * */

#include <aclspv-dev/entrypoint.h>
#include <aclspv-dev/int.h>
#include <aclspv-dev/storage_class.h>
#include <aclspv-dev/worksize.h>

/* a pointer typedef, then a second layer over it */
typedef _StorageBuffer u32* sbo_t;
typedef sbo_t               my_sbo;

__worksize("#1", "#1", "#1")
_GLCompute
void t(
	my_sbo p,
	my_sbo q,
	_StorageBuffer u32* out
) {
	out[0] = p[0] + q[1];
}
