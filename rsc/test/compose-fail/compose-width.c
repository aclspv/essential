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
#include <aclspv-dev/storage_class.h>
#include <aclspv-dev/vec.h>
#include <aclspv-dev/worksize.h>

typedef f32 __attribute__((ext_vector_type(2))) f2;
typedef f32 __attribute__((ext_vector_type(3))) f3;
typedef f32 __attribute__((ext_vector_type(4))) f4;

/** the components add up to five, not four: OpCompositeConstruct has no
 * result width to put them in. */
__attribute__((overloadable)) f4 aclspv_compose_bad(f2 a, f3 b);

_GLCompute
__worksize("#1", "#1", "#1")
void t(
	_Input f4* in,
	_Output f4* out
) {
	f2 a = __builtin_shufflevector(*in, *in, 0, 1);
	f3 b = __builtin_shufflevector(*in, *in, 0, 1, 2);

	*out = aclspv_compose_bad(a, b);
}
