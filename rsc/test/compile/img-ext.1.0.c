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
typedef f32 __attribute__((ext_vector_type(4))) f32x4;
typedef __attribute__((annotate("aclspv_img(4173, 0, 0, 0, 2, 0, -1)")))
struct { f32 m_sampled[1][1]; } aclspv_img_tile;
f32x4 aclspv_img_color_attachment_read(aclspv_img_tile);
f32x4 aclspv_img_color_attachment_read_sample(aclspv_img_tile, u32);
f32 aclspv_img_depth_attachment_read(void);
f32 aclspv_img_depth_attachment_read_sample(u32);
u32 aclspv_img_stencil_attachment_read(void);
u32 aclspv_img_stencil_attachment_read_sample(u32);
__attribute__((annotate("aclspv_execmode0(7)")))
__attribute__((annotate("aclspv_execmodel(4)")))
void main_ext(
    __attribute__((annotate("aclspv_storage_class(0)"))) aclspv_img_tile tile,
    __attribute__((annotate("aclspv_storage_class(3)"))) f32x4* out
) {
    f32x4 c0 = aclspv_img_color_attachment_read(tile);
    f32x4 c1 = aclspv_img_color_attachment_read_sample(tile, 0);
    f32 d0 = aclspv_img_depth_attachment_read();
    f32 d1 = aclspv_img_depth_attachment_read_sample(0);
    u32 s0 = aclspv_img_stencil_attachment_read();
    u32 s1 = aclspv_img_stencil_attachment_read_sample(0);
    *out = c0 + c1 + (f32x4){ d0 + d1, (f32)(s0 + s1), 0.0f, 0.0f };
}
