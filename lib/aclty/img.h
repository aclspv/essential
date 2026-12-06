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

/** @file img.h
 *
 * the opaque image types:
 *
 *   OpTypeImage
 *   OpTypeSampler
 *   OpTypeSampledImage
 *
 * all three are unsized: they are values, never storage. the image type carries
 * the sampled type and the literals of the type; the sampler has no operand;
 * the sampled image wraps one image type.
 * */

#ifndef	aclutil_cxtp_img_h
#define	aclutil_cxtp_img_h

#include "./common.h"

struct aclattr_img_marker_t;

/** the module's `OpTypeImage` id for one set of type operands.
 *
 * the dimension and format capabilities the type requires are emitted with the
 * type, exactly once. the optional access qualifier is emitted only when it is
 * present and the caller has the Kernel capability.
 *
 * @return the type id, or 0 on failure (h_ctx->m_err set).
 * */
aclspv_id_t aclty_mk_img(
		const struct aclattr_img_marker_t*	c_marker,
		const aclty_id_t			c_sampled_type,
		h_aclspv_ctx_t				h_ctx);

/** the module's OpenCL `OpTypeImage` id for one set of type operands.  The
 * sampled type is void, Sampled is 0, MS is 0, Format is Unknown and the
 * access qualifier is required. */
aclspv_id_t aclty_mk_img_cl(
		const struct aclattr_img_marker_t*	c_marker,
		h_aclspv_ctx_t				h_ctx);

/** the module's `OpTypeSampler` id, minted on first use. */
aclspv_id_t aclty_mk_sampler(h_aclspv_ctx_t h_ctx);

/** the module's `OpTypeSampledImage` id for one image type. */
aclspv_id_t aclty_mk_sampled_img(
		const aclty_id_t	c_img,
		h_aclspv_ctx_t		h_ctx);

/** the module's `OpTypeVmeImageINTEL` id for one image type. this is a VENDOR
 * type: the caller declares `SPV_INTEL_device_side_avc_motion_estimation` and
 * `SubgroupAvcMotionEstimationINTEL` first. the function only exists when the
 * build opted into `ACLSPV_SUPPORT_INTEL`. */
#if	__ACLSPV_SUPPORT_INTEL
aclspv_id_t aclty_mk_vme_img(
		const aclty_id_t	c_img,
		CXCursor		c_cur,
		h_aclspv_ctx_t		h_ctx);
#endif

/** 1 when the type is one of the opaque resource handles: image, sampler or
 * sampled image. this is the SEMANTIC predicate; `aclty_is_nopod` is the
 * layout one. */
ae2f_ccpure aclspv_bool_t aclty_is_opaque_resource(
		const aclty_id_t	c,
		const h_aclspv_ctx_t	h_ctx);

#endif
