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
typedef __attribute__((annotate("aclspv_img(1, 0, 0, 0, 1, 0, -1)")))
struct { f32 m_sampled[1][1]; } aclspv_img2d;
typedef __attribute__((annotate("aclspv_sampled_img")))
struct { aclspv_img2d m_img; } aclspv_sampled_img2d;
__attribute__((annotate("aclspv_qcom_weight_texture")))
struct s_qcom_weights { f32x4 m_w; };
typedef __attribute__((annotate("aclspv_qcom_blk_match_texture")))
struct { aclspv_img2d m_img; } aclspv_img_qcom_marker;
f32x4 aclspv_img_box_filter_qcom(aclspv_sampled_img2d, f32x2, f32x2);
f32x4 aclspv_img_vector_read_qcom(aclspv_sampled_img2d, f32x2, i32, u32);
void t_qcom(aclspv_sampled_img2d si) {
    f32x2 c = { 0.0f, 0.0f };
    f32x4 v = aclspv_img_box_filter_qcom(si, c, c);
    v += aclspv_img_vector_read_qcom(si, c, 0, 0);
    (void)v;
}
__attribute__((annotate("aclspv_wrkgroup_size(1, 1, 1)")))
__attribute__((annotate("aclspv_execmodel(5)")))
void t_main(void) {}
