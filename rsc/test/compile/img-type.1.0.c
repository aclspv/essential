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
typedef __attribute__((annotate("aclspv_img(1, 0, 0, 0, 1, 0, -1)")))
struct { f32 m_sampled[1][1]; } aclspv_img2d;
typedef __attribute__((annotate("aclspv_sampler")))
void* aclspv_sampler;
typedef __attribute__((annotate("aclspv_sampled_img")))
struct { aclspv_img2d m_img; } aclspv_sampled_img2d;
__attribute__((annotate("aclspv_wrkgroup_size(1, 1, 1)")))
__attribute__((annotate("aclspv_execmodel(5)")))
void main_img(
    __attribute__((annotate("aclspv_storage_class(0)"))) aclspv_img2d tex,
    __attribute__((annotate("aclspv_storage_class(0)"))) aclspv_sampler smp,
    __attribute__((annotate("aclspv_storage_class(0)"))) aclspv_sampled_img2d comb,
    __attribute__((annotate("aclspv_storage_class(0)"))) aclspv_img2d texs[4]
) {
}
