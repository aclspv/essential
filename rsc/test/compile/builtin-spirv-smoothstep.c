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
#include <aclspv-dev/int.h>
#include <aclspv-dev/storage_class.h>
#include <aclspv-dev/worksize.h>

/** `__builtin_spirv_smoothstep`, undeclared, on f32 scalars. clang knows the
 * name, so the call needs no prototype; the lane matches it by spelling. */

_GLCompute
__worksize("#1", "#1", "#1")
void t(
	_Input i32* in,
	_Output f32* out
) {
	f32 x = (f32)(*in);
	*out = __builtin_spirv_smoothstep(0.0f, 1.0f, x);
}
