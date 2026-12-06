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
typedef unsigned long u64;
typedef float f32;
typedef f32 __attribute__((ext_vector_type(2))) f32x2;
typedef f32 __attribute__((ext_vector_type(4))) f32x4;
typedef __attribute__((annotate("aclspv_img(1, 0, 0, 0, 1, 0, -1)")))
struct { f32 m_sampled[1][1]; } aclspv_img2d;
typedef __attribute__((annotate("aclspv_sampler")))
void* aclspv_sampler;
typedef __attribute__((annotate("aclspv_sampled_img")))
struct { aclspv_img2d m_img; } aclspv_sampled_img2d;
f32x4 aclspv_img_sample_footprint_nv(
    aclspv_sampled_img2d, f32x2, f32x2, u32, u32);
aclspv_img2d aclspv_img_from_u_nv(u64);
u64 aclspv_img_to_u_nv(aclspv_img2d);
aclspv_sampled_img2d aclspv_img_sampled_from_u_nv(u64);
u64 aclspv_img_sampled_to_u_nv(aclspv_sampled_img2d);
void t_take_u64(u64 a, u64 b) {}
void t_take_img(aclspv_img2d a) {}
void t_take_si(aclspv_sampled_img2d a) {}
void aclspv_img_sampler_addressing_mode_nv(u32);
void t_nv(aclspv_sampled_img2d si, u64 h) {
    f32x2 c = { 0.0f, 0.0f };
    aclspv_img_sampler_addressing_mode_nv(64);
    aclspv_img_sample_footprint_nv(si, c, c, 0, 0);
    t_take_u64(aclspv_img_to_u_nv(aclspv_img_from_u_nv(h))
        , aclspv_img_sampled_to_u_nv(aclspv_img_sampled_from_u_nv(h)));
    t_take_img(aclspv_img_from_u_nv(h));
    t_take_si(aclspv_img_sampled_from_u_nv(h));
}
