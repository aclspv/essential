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

#ifndef	aclspv_img_h
#define aclspv_img_h

#include "./flt.h"
#include "./int.h"

/** @file img.h
 *
 * the image family: the opaque image type, the sampler, and the sampled image
 * that pairs them.
 *
 * an image is neither a pointer nor a buffer element. it is an opaque handle
 * that lives behind a `UniformConstant` pointer in the Vulkan lane, or rides a
 * Kernel entry point as a value in the OpenCL lane.
 *
 * the C carrier is a struct whose only member is a multidimensional array of
 * the sampled type, and the array's RANK is the coordinate arity: `2D` is rank
 * 2, `Cube` rank 3, `1D` rank 1, plus one when the image is arrayed. the
 * extents are IGNORED — `[1][1]` and `[4][4]` are the same 2D image — so a
 * carrier written with the wrong rank is refused.
 *
 * the two lanes take DIFFERENT operands for the same C spelling:
 *
 *  - the Vulkan lane uses them as written;
 *  - the OpenCL Kernel lane fixes the sampled type to `void`, `ms` to 0,
 *    `sampled` to 0 and `format` to Unknown, and REQUIRES an access qualifier.
 *
 * so a name here says which lane it is for.
 * */

/** @name raw form
 *
 * `aclspv_img(dim, depth, arrayed, ms, sampled, format, access)`, with each
 * operand a text literal pasted into the annotation.
 *
 * `access` is `-1` to omit the qualifier, which is what the Vulkan lane
 * requires. the names below cover the shapes a shader actually writes; this
 * one stays for anything they do not.
 * */
#define	__img(dim, depth, arrayed, ms, sampled, format, access)	\
	__attribute__((annotate("aclspv_img(" dim ", " depth ", " arrayed ", "	\
		ms ", " sampled ", " format ", " access ")")))

/** @name Vulkan lane: sampled images
 *
 * `sampled = 1`, `format` Unknown, no access qualifier. these read through a
 * sampler or a fetch; they are not written through.
 * */
#define	__img1d			__img("0", "0", "0", "0", "1", "0", "-1")
#define	__img2d			__img("1", "0", "0", "0", "1", "0", "-1")
#define	__img3d			__img("2", "0", "0", "0", "1", "0", "-1")
#define	__img_cube		__img("3", "0", "0", "0", "1", "0", "-1")
#define	__img1d_array		__img("0", "0", "1", "0", "1", "0", "-1")
#define	__img2d_array		__img("1", "0", "1", "0", "1", "0", "-1")

/** @name Vulkan lane: storage images
 *
 * `sampled = 2`: an image whose texels the shader writes. `__img2d_msaa` is
 * the multisampled storage image.
 * */
#define	__img1d_storage		__img("0", "0", "0", "0", "2", "0", "-1")
#define	__img2d_storage		__img("1", "0", "0", "0", "2", "0", "-1")
#define	__img2d_msaa		__img("1", "0", "0", "1", "2", "0", "-1")

/** the EXT tile image: rank 2, and it reads the tile's colour attachment. */
#define	__tile_image		__img("4173", "0", "0", "0", "2", "0", "-1")

/** @name OpenCL Kernel lane
 *
 * the Kernel lane ignores the carrier's element type — the sampled type is
 * always `void` — so the sampled type is the only operand that stays put.
 * `dim` is 1D/2D/3D; `arrayed` is allowed only for 1D/2D. the ACCESS
 * qualifier is what varies, and it is required.
 *
 * a name here is the Kernel lane's; using one in a Vulkan module is refused,
 * because Vulkan requires the qualifier to be omitted.
 * */
#define	__kimg1d		__img("0", "0", "0", "0", "0", "0", "0")
#define	__kimg1d_array		__img("0", "0", "1", "0", "0", "0", "0")
#define	__kimg2d		__img("1", "0", "0", "0", "0", "0", "0")
#define	__kimg2d_array		__img("1", "0", "1", "0", "0", "0", "0")
#define	__kimg3d		__img("2", "0", "0", "0", "0", "0", "0")

/** the same shapes, written through: `access` 1 is write-only, 2 is
 * read-write. */
#define	__kimg2d_wo		__img("1", "0", "0", "0", "0", "0", "1")
#define	__kimg2d_rw		__img("1", "0", "0", "0", "0", "0", "2")
#define	__kimg2d_array_rw	__img("1", "0", "1", "0", "0", "0", "2")

/** @name sampler and sampled image
 *
 * `__sampler` marks a declaration as `OpTypeSampler`. C has no such type, so
 * the carrier is a `void*` handle and the MARKER is what makes the type.
 *
 * `__sampled_image` marks a struct of ONE image type as `OpTypeSampledImage` —
 * the pair a sampling instruction takes. it is opaque and unsized, like the
 * image it wraps, and `aclspv_img_sampled` makes one from an image and a
 * sampler.
 * */
#define	__sampler		__attribute__((annotate("aclspv_sampler")))
#define	__sampled_image		__attribute__((annotate("aclspv_sampled_img")))

/** @name descriptor heap
 *
 * `__untyped_ptr(storage_class)` marks a carrier as the untyped-pointer
 * descriptor heap: it emits `OpUntypedVariableKHR` rather than `OpVariable`
 * plus `OpLoad`. the argument names the storage class the heap lives in, and
 * the carrier is a struct of one member, or a plain `void*`.
 * */
#define	__untyped_ptr(storage_class)	\
	__attribute__((annotate("aclspv_untyped_ptr(" storage_class ")")))

#endif
