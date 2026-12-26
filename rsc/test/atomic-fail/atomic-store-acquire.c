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
 * acquire on a pure store: `aclspv_atom_store` returns nothing, so an
 * Acquire side has no load to order against.
 *
 * `0x102` is Acquire | WorkgroupMemory. the compiler must refuse it rather
 * than emit an instruction the validator rejects.
 * */

#include <aclspv-dev/atom.h>
#include <aclspv-dev/entrypoint.h>
#include <aclspv-dev/storage_class.h>
#include <aclspv-dev/worksize.h>

__aclspv_atom_store(u32, );

_GLCompute
__worksize("#1", "#1", "#1")
void t(
	_Workgroup u32* w
) {
	aclspv_atom_store(w, 2, 0x102, (u32)1);
}
