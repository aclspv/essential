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

typedef unsigned int u32;
typedef int i32;
typedef float f32;
typedef f32 __attribute__((ext_vector_type(2))) f32x2;
typedef f32 __attribute__((ext_vector_type(4))) f32x4;
typedef i32 __attribute__((ext_vector_type(2))) i32x2;
typedef u32 __attribute__((ext_vector_type(2))) u32x2;

typedef __attribute__((annotate("aclspv_img(1, 0, 0, 0, 1, 0, -1)")))
struct { f32 m_sampled[1][1]; } aclspv_img2d;
typedef __attribute__((annotate("aclspv_img(1, 0, 0, 0, 2, 0, -1)")))
struct { f32 m_sampled[1][1]; } aclspv_img2d_u;
typedef __attribute__((annotate("aclspv_sampler")))
void* aclspv_sampler;
typedef __attribute__((annotate("aclspv_sampled_img")))
struct { aclspv_img2d m_img; } aclspv_sampled_img2d;

aclspv_sampled_img2d aclspv_img_sampled(aclspv_img2d, aclspv_sampler);
f32x4 aclspv_img_sample_implicit_lod(aclspv_sampled_img2d, f32x2, u32, ...);
f32x4 aclspv_img_sample_explicit_lod(aclspv_sampled_img2d, f32x2, u32, ...);
f32x4 aclspv_img_fetch(aclspv_img2d, i32x2, u32, ...);
f32x4 aclspv_img_gather(aclspv_sampled_img2d, f32x2, i32, u32, ...);
f32x4 aclspv_img_read(aclspv_img2d_u, i32x2, u32, ...);
void aclspv_img_write(aclspv_img2d_u, i32x2, f32x4, u32, ...);
u32 aclspv_img_query_levels(aclspv_img2d);
u32x2 aclspv_img_query_size(aclspv_img2d_u);

__attribute__((annotate("aclspv_execmode0(7)")))
__attribute__((annotate("aclspv_execmodel(4)")))
void main_img(
    __attribute__((annotate("aclspv_storage_class(0)"))) aclspv_img2d img,
    __attribute__((annotate("aclspv_storage_class(0)"))) aclspv_img2d_u simg,
    __attribute__((annotate("aclspv_storage_class(0)"))) aclspv_sampler smp,
    __attribute__((annotate("aclspv_storage_class(0)"))) aclspv_sampled_img2d comb,
    __attribute__((annotate("aclspv_storage_class(0)"))) aclspv_img2d texs[4],
    __attribute__((annotate("aclspv_storage_class(3)"))) f32x4* out
) {
    f32x2 coord = { 0.0f, 0.0f };
    i32x2 icoord = { 0, 0 };
    f32x4 c0 = aclspv_img_sample_implicit_lod(comb, coord, 0);
    f32x4 c1 = aclspv_img_sample_implicit_lod(
        aclspv_img_sampled(img, smp), coord, 0);
    f32x4 c2 = aclspv_img_sample_explicit_lod(comb, coord, 2, 0.0f);
    f32x4 c3 = aclspv_img_fetch(img, icoord, 0);
    f32x4 c4 = aclspv_img_gather(comb, coord, 0, 0);
    f32x4 c5 = aclspv_img_read(simg, icoord, 0);
    aclspv_img_write(simg, icoord, c0, 0);
    u32 lv = aclspv_img_query_levels(img);
    u32x2 sz = aclspv_img_query_size(simg);
    *out = c0 + c1 + c2 + c3 + c4 + c5
        + (f32x4){ (f32)lv, (f32)sz[0], 0.0f, 0.0f };
}
