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
typedef u32 u32x3 __attribute__((ext_vector_type(3)));
typedef AC("aclspv_img(0, 0, 0, 0, 0, 0, 0)")
struct { u32 m[1]; } img1d;
typedef AC("aclspv_img(2, 0, 0, 0, 0, 0, 0)")
struct { u32 m[1][1][1]; } img3d;
typedef AC("aclspv_img(1, 0, 1, 0, 0, 0, 0)")
struct { u32 m[1][1][1]; } img2da;
u32 aclspv_img_query_size_lod(img1d, u32) __attribute__((overloadable));
u32x3 aclspv_img_query_size_lod(img3d, u32) __attribute__((overloadable));
u32x3 aclspv_img_query_size_lod(img2da, u32) __attribute__((overloadable));
AC("aclspv_execmodel(6)")
AC("aclspv_wrkgroup_size(1,1,1)")
void k1(img1d img, AC("aclspv_storage_class(5)") u32 *out) {
    out[0] = aclspv_img_query_size_lod(img, 0u);
}
AC("aclspv_execmodel(6)")
AC("aclspv_wrkgroup_size(1,1,1)")
void k3(img3d img, AC("aclspv_storage_class(5)") u32 *out) {
    u32x3 s = aclspv_img_query_size_lod(img, 0u);
    out[0] = s[0] + s[1] + s[2];
}
AC("aclspv_execmodel(6)")
AC("aclspv_wrkgroup_size(1,1,1)")
void ka(img2da img, AC("aclspv_storage_class(5)") u32 *out) {
    u32x3 s = aclspv_img_query_size_lod(img, 0u);
    out[0] = s[0] + s[1] + s[2];
}
