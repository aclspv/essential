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
typedef float f32;
typedef f32 __attribute__((ext_vector_type(2))) f32x2;
typedef f32 __attribute__((ext_vector_type(4))) f32x4;
typedef __attribute__((annotate("aclspv_img(1, 0, 0, 0, 1, 0, -1)")))
struct { f32 m_sampled[1][1]; } aclspv_img2d;
typedef __attribute__((annotate("aclspv_sampled_img")))
struct { aclspv_img2d m_img; } aclspv_sampled_img2d;
typedef struct { u32 m_residency; f32x4 m_value; } sparse4;
sparse4 aclspv_img_sparse_sample_implicit_lod(
    aclspv_sampled_img2d, f32x2, u32, ...);
_Bool aclspv_img_sparse_texels_resident(u32);
__attribute__((annotate("aclspv_execmode0(7)")))
__attribute__((annotate("aclspv_execmodel(4)")))
void main_sparse(
    __attribute__((annotate("aclspv_storage_class(0)"))) aclspv_sampled_img2d si,
    __attribute__((annotate("aclspv_storage_class(3)"))) f32x4* out
) {
    f32x2 coord = { 0.0f, 0.0f };
    sparse4 r = aclspv_img_sparse_sample_implicit_lod(si, coord, 0);
    if(aclspv_img_sparse_texels_resident(r.m_residency)) {
        *out = r.m_value;
    } else {
        *out = (f32x4){ 0.0f, 0.0f, 0.0f, 0.0f };
    }
}
