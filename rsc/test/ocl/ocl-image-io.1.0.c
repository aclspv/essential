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

typedef i32 __attribute__((ext_vector_type(2))) i32x2;
typedef u32 __attribute__((ext_vector_type(2))) u32x2;
typedef u32 __attribute__((ext_vector_type(4))) u32x4;

#define AC(a) __attribute__((annotate(a)))
typedef __kimg2d_rw struct { u32 m_sampled[1][1]; } aclspv_img2d;
u32x4 aclspv_img_read(aclspv_img2d, i32x2, u32, ...);
void aclspv_img_write(aclspv_img2d, i32x2, u32x4, u32, ...);
u32x2 aclspv_img_query_size(aclspv_img2d);
u32 aclspv_img_query_levels(aclspv_img2d);
_Kernel
__worksize("#1", "#1", "#1")
void k(aclspv_img2d img,
	_CrossWorkgroup u32 *out) {
	i32x2 c = { 0, 0 };
	u32x4 v = aclspv_img_read(img, c, 0x1000);
	aclspv_img_write(img, c, v, 0x2000);
	u32x2 sz = aclspv_img_query_size(img);
	u32 lv = aclspv_img_query_levels(img);
	out[0] = v[0] + sz[0] + lv;
}
