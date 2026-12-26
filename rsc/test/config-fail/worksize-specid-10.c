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
 * `aclspv-dev/worksize.h` with a `&` operand, at SPIR-V 1.0.
 *
 * the `&` sigil makes the operand a specialization-constant id, which puts the
 * declaration behind the "workgroup size id is for spirv 1.2" guard. this test
 * asserts that the guard is reached — the source is deliberately one the
 * compiler must refuse at 1.0.
 * */

#include <aclspv-dev/entrypoint.h>
#include <aclspv-dev/int.h>
#include <aclspv-dev/storage_class.h>
#include <aclspv-dev/worksize.h>

_GLCompute
__worksize("&1", "&2", "&4")
void t(
	_StorageBuffer u32* out
) {
	out[0] = 1;
}
