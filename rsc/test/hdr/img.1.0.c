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
 * the Vulkan lane in the first function, the OpenCL Kernel lane in the second.
 * the driver checks that each carrier reaches the module as the `OpTypeImage`
 * its operand list names — the dimension, and whether it is sampled.
 * */

#include <aclspv-dev/entrypoint.h>
#include <aclspv-dev/flt.h>
#include <aclspv-dev/img.h>
#include <aclspv-dev/int.h>
#include <aclspv-dev/storage_class.h>
#include <aclspv-dev/vec.h>
#include <aclspv-dev/worksize.h>

typedef __vec(f32, 2) f32x2;
typedef __vec(f32, 4) f32x4;

/* Vulkan lane: a sampled 2D image, a sampler, and the pair. */
typedef __img2d         struct { f32 m_sampled[1][1]; } img2d;
typedef __sampler         void* sampler_t;
typedef __sampled_image   struct { img2d m_img; } sampled2d;

sampled2d aclspv_img_sampled(img2d, sampler_t);
/* explicit LOD: an implicit derivative needs a DerivativeGroup execution
 * mode, which GLCompute does not carry. */
f32x4 aclspv_img_sample_explicit_lod(sampled2d, f32x2, u32, ...);

_GLCompute
__worksize("#1", "#1", "#1")
void t(
	_UniformConstant img2d in,
	_UniformConstant sampler_t smp,
	_StorageBuffer f32* out
) {
	f32x2 coord = { 0.0f, 0.0f };

	f32x4 c = aclspv_img_sample_explicit_lod(
		aclspv_img_sampled(in, smp), coord, 2, 0.0f);

	*out = c[0];
}
