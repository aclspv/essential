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
struct s_vme_img { aclspv_img2d m_img; }
    __attribute__((annotate("aclspv_vme_img")));
struct s_vme_img aclspv_vme_img(aclspv_sampler);
void t_take_vme(struct s_vme_img v) {}
void t_vme(aclspv_sampler smp) {
    t_take_vme(aclspv_vme_img(smp));
}
