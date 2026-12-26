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
#include <aclspv-dev/flt.h>
#include <aclspv-dev/int.h>
#include <aclspv-dev/storage_class.h>
#include <aclspv-dev/vec.h>
#include <aclspv-dev/worksize.h>

typedef f32 __attribute__((ext_vector_type(2))) f32x2;
typedef f32 __attribute__((ext_vector_type(4))) f32x4;

/** a f32x2 is 64 bits and a u32 is 32: OpBitcast has no result size for the
 * source. */
__attribute__((overloadable)) u32 aclspv_bitcast_bad(f32x2 x);

_GLCompute
__worksize("#1", "#1", "#1")
void t(
	_Input f32x4* in,
	_Output u32* out
) {
	f32x2 lo = __builtin_shufflevector(*in, *in, 0, 1);

	*out = aclspv_bitcast_bad(lo);
}
