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
#include <aclspv-dev/img.h>
#include <aclspv-dev/int.h>
#include <aclspv-dev/storage_class.h>
#include <aclspv-dev/vec.h>
#include <aclspv-dev/worksize.h>

typedef i32 __attribute__((ext_vector_type(2))) i32x2;
typedef f32 __attribute__((ext_vector_type(4))) f32x4;
typedef u32 __attribute__((ext_vector_type(2))) u32x2;

#define AC(a) __attribute__((annotate(a)))
typedef __kimg2d struct { f32 m_sampled[1][1]; } aclspv_img2d;
typedef __sampler void* aclspv_sampler_t;
typedef __sampled_image
struct { aclspv_img2d m_img; } aclspv_sampled_img2d;
aclspv_sampled_img2d aclspv_img_sampled(aclspv_img2d, aclspv_sampler_t);
f32x4 aclspv_img_sample_explicit_lod(aclspv_sampled_img2d, i32x2, u32, ...);
aclspv_img2d aclspv_img_from_sampled(aclspv_sampled_img2d);
u32x2 aclspv_img_query_size(aclspv_img2d);
_Kernel
__worksize("#1", "#1", "#1")
void k(aclspv_img2d img, aclspv_sampler_t smp, _CrossWorkgroup u32 *out) {
	i32x2 c = { 0, 0 };
	aclspv_sampler_t s = smp;
	aclspv_sampled_img2d si = aclspv_img_sampled(img, s);
	f32x4 v = aclspv_img_sample_explicit_lod(si, c, 0x2, 0.0f);
	u32x2 sz = aclspv_img_query_size(aclspv_img_from_sampled(si));
	out[0] = (u32)v[0] + sz[0];
}
