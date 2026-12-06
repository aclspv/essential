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
typedef i32 __attribute__((ext_vector_type(2))) i32x2;
struct s_uimg { u32 m_sampled[1][1]; }
    __attribute__((annotate("aclspv_img(1, 0, 0, 0, 2, 0, -1)")))
    __attribute__((annotate("aclspv_untyped_ptr(0)")));
struct s_uimg aclspv_img_untyped_texel_pointer_ext(struct s_uimg, i32x2, u32);
u32 aclspv_atom_add(struct s_uimg, u32, u32, u32) __attribute__((overloadable));
__attribute__((annotate("aclspv_execmode0(7)")))
__attribute__((annotate("aclspv_execmodel(4)")))
void main_texel(
    __attribute__((annotate("aclspv_storage_class(0)"))) struct s_uimg img,
    __attribute__((annotate("aclspv_storage_class(3)"))) u32* out
) {
    i32x2 t = { 0, 0 };
    *out = aclspv_atom_add(
        aclspv_img_untyped_texel_pointer_ext(img, t, 0), 2, 0x108, 1);
}
