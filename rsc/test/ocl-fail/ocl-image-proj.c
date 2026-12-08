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

#include <aclspv/entrypoint.h>
#include <aclspv/img.h>
#include <aclspv/storage_class.h>
#include <aclspv/worksize.h>

#define AC(a) __attribute__((annotate(a)))
typedef unsigned int u32;
typedef int i32;
typedef float f32;
typedef i32 i32x2 __attribute__((ext_vector_type(2)));
typedef f32 f32x3 __attribute__((ext_vector_type(3)));
typedef __kimg2d struct { f32 m_sampled[1][1]; } aclspv_img2d;
typedef AC("aclspv_sampler") void* aclspv_sampler_t;
typedef AC("aclspv_sampled_img")
struct { aclspv_img2d m_img; } aclspv_sampled_img2d;
aclspv_sampled_img2d aclspv_img_sampled(aclspv_img2d, aclspv_sampler_t);
f32x3 aclspv_img_sample_proj_explicit_lod(aclspv_sampled_img2d, f32x3, u32, ...);
_Kernel
__worksize("#1", "#1", "#1")
void k(aclspv_img2d img, aclspv_sampler_t smp, _CrossWorkgroup u32 *out) {
    f32x3 c = { 0.0f, 0.0f, 1.0f };
    f32x3 v = aclspv_img_sample_proj_explicit_lod(aclspv_img_sampled(img, smp), c, 0x2, 0.0f);
    out[0] = (u32)v[0];
}
