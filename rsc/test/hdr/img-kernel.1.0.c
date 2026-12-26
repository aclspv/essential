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
 * `aclspv-dev/img.h`: the image, sampler and sampled-image names.
 *
 * the OpenCL Kernel lane.
 * the driver checks that each carrier reaches the module as the `OpTypeImage`
 * its operand list names — the dimension, and whether it is sampled.
 * */

#include <aclspv-dev/entrypoint.h>
#include <aclspv-dev/img.h>
#include <aclspv-dev/int.h>
#include <aclspv-dev/storage_class.h>
#include <aclspv-dev/worksize.h>

/* OpenCL Kernel lane: the same numbers mean a different image. */
typedef __kimg2d        struct { u32 m_sampled[1][1]; } kimg2d;

u32 aclspv_img_query_format(kimg2d);
u32 aclspv_img_query_order(kimg2d);

_Kernel
__worksize("#1", "#1", "#1")
void k(
	kimg2d in,
	_CrossWorkgroup u32* res
) {
	*res = aclspv_img_query_format(in) + aclspv_img_query_order(in);
}
