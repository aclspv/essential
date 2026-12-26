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
#include <aclspv-dev/vec.h>
#include <aclspv-dev/worksize.h>

typedef f32 __attribute__((ext_vector_type(4))) f32x4;

/** `__builtin_spirv_smoothstep`, undeclared, on f32x4. the builtin is
 * generic, so a vector overload lands on the same lane and one SmoothStep
 * covers all four components. */

_GLCompute
__worksize("#1", "#1", "#1")
void t(
	_Input f32x4* in,
	_Output f32x4* out
) {
	f32x4 x = *in;
	f32x4 lo = { 0.f, 0.f, 0.f, 0.f };
	f32x4 hi = { 1.f, 1.f, 1.f, 1.f };

	*out = __builtin_spirv_smoothstep(lo, hi, x);
}
