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
 * a marker ONE TYPEDEF LAYER DOWN still reaches the use site.
 *
 * `__sampler` and `__named_barrier_t` carry their marker on a typedef, and a
 * shader is free to wrap that typedef again. the type layer walks the TYPEDEF
 * CHAIN, so the wrapper is still an `OpTypeSampler` / `OpTypeNamedBarrier`
 * rather than the carrier's bare shape.
 *
 * both carriers below are wrapped once more before use.
 * */

#include <aclspv-dev/barrier.h>
#include <aclspv-dev/entrypoint.h>
#include <aclspv-dev/flt.h>
#include <aclspv-dev/img.h>
#include <aclspv-dev/int.h>
#include <aclspv-dev/storage_class.h>
#include <aclspv-dev/vec.h>
#include <aclspv-dev/worksize.h>

typedef __vec(f32, 2) f32x2;
typedef __vec(f32, 4) f32x4;

typedef __img2d          struct { f32 m_sampled[1][1]; } img2d;
typedef __sampler        void* sampler_t;
typedef __sampled_image  struct { img2d m_img; } sampled2d;

/* ONE LAYER OF WRAPPING over each marked carrier */
typedef sampler_t         my_smp;

sampled2d aclspv_img_sampled(img2d, my_smp);
f32x4 aclspv_img_sample_explicit_lod(sampled2d, f32x2, u32, ...);

__worksize("#1", "#1", "#1")
_GLCompute
void t(
	_UniformConstant img2d in,
	_UniformConstant my_smp s,
	_StorageBuffer f32* out
) {
	f32x2 coord = { 0.0f, 0.0f };
	f32x4 c = aclspv_img_sample_explicit_lod(
			aclspv_img_sampled(in, s), coord, 2, 0.0f);

	out[0] = c[0];
}
