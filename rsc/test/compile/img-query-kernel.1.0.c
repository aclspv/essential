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
typedef __attribute__((annotate("aclspv_img(1, 0, 0, 0, 0, 0, 0)")))
struct { f32 m_sampled[1][1]; } aclspv_img2d;
u32 aclspv_img_query_format(aclspv_img2d);
u32 aclspv_img_query_order(aclspv_img2d);
u32 t_query(aclspv_img2d img) {
    return aclspv_img_query_format(img) + aclspv_img_query_order(img);
}
