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

#define AC(a) __attribute__((annotate(a)))
typedef unsigned int u32;
typedef float f32;
typedef f32 f32x3 __attribute__((ext_vector_type(3)));
typedef f32 f32x4 __attribute__((ext_vector_type(4)));
typedef AC("aclspv_img(0, 0, 0, 0, 0, 0, 0)") struct { f32 m[1]; } img1d;
typedef AC("aclspv_img(2, 0, 0, 0, 0, 0, 0)") struct { f32 m[1][1][1]; } img3d;
typedef AC("aclspv_img(1, 0, 1, 0, 0, 0, 0)") struct { f32 m[1][1][1]; } img2da;
typedef AC("aclspv_sampler") void* sampler_t;
typedef AC("aclspv_sampled_img") struct { img1d m_img; } si1d;
typedef AC("aclspv_sampled_img") struct { img3d m_img; } si3d;
typedef AC("aclspv_sampled_img") struct { img2da m_img; } si2da;
si1d aclspv_img_sampled(img1d, sampler_t) __attribute__((overloadable));
si3d aclspv_img_sampled(img3d, sampler_t) __attribute__((overloadable));
si2da aclspv_img_sampled(img2da, sampler_t) __attribute__((overloadable));
f32x4 aclspv_img_sample_explicit_lod(si1d, f32, u32, ...) __attribute__((overloadable));
f32x4 aclspv_img_sample_explicit_lod(si3d, f32x3, u32, ...) __attribute__((overloadable));
f32x4 aclspv_img_sample_explicit_lod(si2da, f32x3, u32, ...) __attribute__((overloadable));
AC("aclspv_execmodel(6)") AC("aclspv_wrkgroup_size(1,1,1)")
void k1(img1d img, sampler_t smp, AC("aclspv_storage_class(5)") u32 *out) {
    f32x4 v = aclspv_img_sample_explicit_lod(aclspv_img_sampled(img, smp), 0.0f, 0x2, 0.0f);
    out[0] = (u32)v[0];
}
AC("aclspv_execmodel(6)") AC("aclspv_wrkgroup_size(1,1,1)")
void k3(img3d img, sampler_t smp, AC("aclspv_storage_class(5)") u32 *out) {
    f32x3 c = { 0.0f, 0.0f, 0.0f };
    f32x4 v = aclspv_img_sample_explicit_lod(aclspv_img_sampled(img, smp), c, 0x2, 0.0f);
    out[0] = (u32)v[0];
}
AC("aclspv_execmodel(6)") AC("aclspv_wrkgroup_size(1,1,1)")
void ka(img2da img, sampler_t smp, AC("aclspv_storage_class(5)") u32 *out) {
    f32x3 c = { 0.0f, 0.0f, 0.0f };
    f32x4 v = aclspv_img_sample_explicit_lod(aclspv_img_sampled(img, smp), c, 0x2, 0.0f);
    out[0] = (u32)v[0];
}
