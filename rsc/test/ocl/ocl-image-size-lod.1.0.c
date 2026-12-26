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

#include <aclspv-dev/entrypoint.h>
#include <aclspv-dev/img.h>
#include <aclspv-dev/int.h>
#include <aclspv-dev/storage_class.h>
#include <aclspv-dev/vec.h>
#include <aclspv-dev/worksize.h>

typedef u32 __attribute__((ext_vector_type(3))) u32x3;

#define AC(a) __attribute__((annotate(a)))
typedef __kimg1d struct { u32 m[1]; } img1d;
typedef __kimg3d struct { u32 m[1][1][1]; } img3d;
typedef __kimg2d_array struct { u32 m[1][1][1]; } img2da;
u32 aclspv_img_query_size_lod(img1d, u32) __attribute__((overloadable));
u32x3 aclspv_img_query_size_lod(img3d, u32) __attribute__((overloadable));
u32x3 aclspv_img_query_size_lod(img2da, u32) __attribute__((overloadable));
_Kernel
__worksize("#1", "#1", "#1")
void k1(img1d img, _CrossWorkgroup u32 *out) {
	out[0] = aclspv_img_query_size_lod(img, 0u);
}
_Kernel
__worksize("#1", "#1", "#1")
void k3(img3d img, _CrossWorkgroup u32 *out) {
	u32x3 s = aclspv_img_query_size_lod(img, 0u);
	out[0] = s[0] + s[1] + s[2];
}
_Kernel
__worksize("#1", "#1", "#1")
void ka(img2da img, _CrossWorkgroup u32 *out) {
	u32x3 s = aclspv_img_query_size_lod(img, 0u);
	out[0] = s[0] + s[1] + s[2];
}
