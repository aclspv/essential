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
 * the `aclspv_nbar` marker through TWO typedef layers.
 *
 * `__named_barrier_t` carries the marker; this shader wraps it once more and
 * uses the wrapper. a named barrier must still become `OpTypeNamedBarrier`, and
 * the wait must still lower in place.
 *
 * the Vulkan/shader lane is the one that lowers it; the OpenCL lane refuses
 * `OpMemoryNamedBarrier`. the module needs SPIR-V 1.1 for a named barrier.
 * */

#include <aclspv-dev/barrier.h>
#include <aclspv-dev/entrypoint.h>
#include <aclspv-dev/int.h>
#include <aclspv-dev/storage_class.h>
#include <aclspv-dev/worksize.h>

/* ONE LAYER OF WRAPPING over the marked carrier */
typedef __named_barrier_t	my_barrier;

my_barrier aclspv_nbar_init(u32 n);

__worksize("#1", "#1", "#1")
_GLCompute
void k(
	_Output u32* res
) {
	u32 n = *res;
	my_barrier b = aclspv_nbar_init(n);

	aclspv_nmembar(b, 2, 0x108);
	aclspv_nmembar(aclspv_nbar_init(n), 2, 0x108);

	*res = n;
}
