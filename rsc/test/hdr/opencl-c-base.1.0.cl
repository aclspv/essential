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

#include <aclspv-dev/opencl-c-base.h>
#include <aclspv-dev/worksize.h>

/**
 * `opencl-c-base.h`: the OpenCL-C dialect surface.
 *
 * the header pulls in the device headers this project provides and gives the
 * Kernel lane its spellings. this shader uses them the way an OpenCL C source
 * would: `__kernel` for the entry point, `__global` for a buffer, `__local`
 * for workgroup memory, and a plain `__attribute__` only where the header has
 * no word yet (the workgroup size).
 * */

/*
 * this is a `.cl` translation unit: the OpenCL C words below are what the
 * header exists for. the marker is what the compiler reads; the trailing
 * keyword is for the OpenCL frontend.
 * */

__kernel
__worksize("#1", "#1", "#1")
void k(
	__global u32* in,
	__global u32* out,
	__local u32* tmp
) {
	tmp[0] = in[0];
	tmp[1] = in[1];

	aclspv_ctlbar(2, 2, 0x110);

	out[0] = tmp[0] + tmp[1];

	aclspv_membar(2, 0x110);
}
