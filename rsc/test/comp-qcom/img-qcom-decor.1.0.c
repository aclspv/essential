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
struct s_qcom_bm_img { f32 m_sampled[1][1]; }
    __attribute__((annotate("aclspv_img(1, 0, 0, 0, 1, 0, -1)")))
    __attribute__((annotate("aclspv_qcom_blk_match_texture")));
struct s_qcom_weights { f32x4 m_w; }
    __attribute__((annotate("aclspv_qcom_weight_texture")));
typedef __attribute__((annotate("aclspv_sampled_img")))
struct { struct s_qcom_bm_img m_img; } sampled_qcom_bm;
sampled_qcom_bm aclspv_img_sampled(struct s_qcom_bm_img, void*);
f32x4 aclspv_img_sample_weighted_qcom(sampled_qcom_bm, f32x2, f32x4);
f32x4 aclspv_img_box_filter_qcom(sampled_qcom_bm, f32x2, f32x2);
f32 aclspv_img_block_match_ssd_qcom(
    sampled_qcom_bm, f32x2, sampled_qcom_bm, f32x2, f32x2);
f32 aclspv_img_block_match_sad_qcom(
    sampled_qcom_bm, f32x2, sampled_qcom_bm, f32x2, f32x2);
f32x4 aclspv_img_block_match_window_ssd_qcom(
    sampled_qcom_bm, f32x2, sampled_qcom_bm, f32x2, f32x2);
f32x4 aclspv_img_block_match_window_sad_qcom(
    sampled_qcom_bm, f32x2, sampled_qcom_bm, f32x2, f32x2);
f32x4 aclspv_img_block_match_gather_ssd_qcom(
    sampled_qcom_bm, f32x2, sampled_qcom_bm, f32x2, f32x2);
f32x4 aclspv_img_block_match_gather_sad_qcom(
    sampled_qcom_bm, f32x2, sampled_qcom_bm, f32x2, f32x2);
__attribute__((annotate("aclspv_execmode0(7)")))
__attribute__((annotate("aclspv_execmodel(4)")))
void main_decor(
    __attribute__((annotate("aclspv_storage_class(0)"))) struct s_qcom_bm_img bm_img,
    __attribute__((annotate("aclspv_storage_class(0)")))
    __attribute__((annotate("aclspv_sampler")))
    __attribute__((annotate("aclspv_qcom_blk_match_sampler"))) void* bm_smp,
    __attribute__((annotate("aclspv_storage_class(12)"))) struct s_qcom_weights* w,
    __attribute__((annotate("aclspv_storage_class(3)"))) f32x4* out
) {
    f32x2 c = { 0.0f, 0.0f };
    aclspv_img_sample_weighted_qcom(
        aclspv_img_sampled(bm_img, bm_smp), c, w->m_w);
    aclspv_img_box_filter_qcom(
        aclspv_img_sampled(bm_img, bm_smp), c, c);
    aclspv_img_block_match_ssd_qcom(
        aclspv_img_sampled(bm_img, bm_smp), c,
        aclspv_img_sampled(bm_img, bm_smp), c, c);
    aclspv_img_block_match_sad_qcom(
        aclspv_img_sampled(bm_img, bm_smp), c,
        aclspv_img_sampled(bm_img, bm_smp), c, c);
    aclspv_img_block_match_window_ssd_qcom(
        aclspv_img_sampled(bm_img, bm_smp), c,
        aclspv_img_sampled(bm_img, bm_smp), c, c);
    aclspv_img_block_match_window_sad_qcom(
        aclspv_img_sampled(bm_img, bm_smp), c,
        aclspv_img_sampled(bm_img, bm_smp), c, c);
    aclspv_img_block_match_gather_ssd_qcom(
        aclspv_img_sampled(bm_img, bm_smp), c,
        aclspv_img_sampled(bm_img, bm_smp), c, c);
    aclspv_img_block_match_gather_sad_qcom(
        aclspv_img_sampled(bm_img, bm_smp), c,
        aclspv_img_sampled(bm_img, bm_smp), c, c);
    *out = w->m_w;
}
