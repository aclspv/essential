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
typedef __attribute__((annotate("aclspv_img(1, 0, 0, 0, 1, 0, -1)")))
struct { f32 m_sampled[1][1]; } aclspv_img2d;
typedef __attribute__((annotate("aclspv_img(1, 0, 0, 0, 2, 0, -1)")))
struct { f32 m_sampled[1][1]; } aclspv_img2d_storage;
typedef __attribute__((annotate("aclspv_sampler")))
void* aclspv_sampler;
typedef __attribute__((annotate("aclspv_sampled_img")))
struct { aclspv_img2d m_img; } aclspv_sampled_img2d;
aclspv_img2d aclspv_img_from_handle(u64);
aclspv_sampler aclspv_img_sampler_from_handle(u64);
aclspv_sampled_img2d aclspv_img_sampled_from_handle(u64);
u32 aclspv_img_subgrp_blk_read_intel(aclspv_img2d_storage, u32);
void aclspv_img_subgrp_blk_write_intel(aclspv_img2d_storage, u32, u32);
u32 aclspv_img_subgrp_media_blk_read_intel(aclspv_img2d_storage, u32, u32, u32);
void aclspv_img_subgrp_media_blk_write_intel(
    aclspv_img2d_storage, u32, u32, u32, u32);
void t_take(aclspv_img2d a, aclspv_sampler b, aclspv_sampled_img2d c) {}
void t_take_u32(u32 a) {}
void t_intel(aclspv_img2d_storage simg, u64 h) {
    t_take(aclspv_img_from_handle(h)
        , aclspv_img_sampler_from_handle(h)
        , aclspv_img_sampled_from_handle(h));
    t_take_u32(aclspv_img_subgrp_blk_read_intel(simg, 0));
    aclspv_img_subgrp_blk_write_intel(simg, 0, 0);
    t_take_u32(aclspv_img_subgrp_media_blk_read_intel(simg, 0, 1, 1));
    aclspv_img_subgrp_media_blk_write_intel(simg, 0, 1, 1, 0);
}
