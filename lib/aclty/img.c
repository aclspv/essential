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

#include "./img.h"
#include "./implutil.h"
#include "./default.h"
#include "../aclty.h"

#include <aclattr/img.h>

#include <aclctx/err.h>
#include <aclctx/vendor.h>
#include <aclutil/emitx.h>
#include <aclctx/capability.h>
#include <aclctx/extension.h>
#include <aclmem.h>
#include <acldiag/loc.h>

#include <util/log.h>

/** add the capability a format operand needs.
 *
 * only the formats the shader environments can spell are accepted here: the
 * QCOM vector formats are vendor instructions and are left for their own
 * extension.
 */
static aclspv_bool_t s_img_format_cap(
		const aclspv_wrd_t	c_format,
		CXCursor		c_cur,
		h_aclspv_ctx_t		h_ctx
		) {
	switch((unsigned)c_format) {
		case 0:	/** Unknown */
			return 0;

		/** the core shader formats. */
		case 1:
		case 2:
		case 3:
		case 4:
		case 5:
		case 21:
		case 22:
		case 23:
		case 24:
		case 30:
		case 31:
		case 32:
		case 33:
			ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
						h_ctx, SpvCapabilityShader, c_cur))
				return 1;

			return 0;

		/** the extended storage formats. */
		case 6:
		case 7:
		case 8:
		case 9:
		case 10:
		case 11:
		case 12:
		case 13:
		case 14:
		case 15:
		case 16:
		case 17:
		case 18:
		case 19:
		case 20:
		case 25:
		case 26:
		case 27:
		case 28:
		case 29:
		case 34:
		case 35:
		case 36:
		case 37:
		case 38:
		case 39:
			ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
						h_ctx
						, SpvCapabilityStorageImageExtendedFormats
						, c_cur))
				return 1;

			return 0;

		/** the 64-bit integer formats, defined by their extension. */
		case 40:
		case 41:
			ae2f_ifezerr(aclctx_add_extension_by_flag_cursor(
						h_ctx, "SPV_EXT_shader_image_int64", c_cur))
				return 1;

			ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
						h_ctx, SpvCapabilityInt64ImageEXT, c_cur))
				return 1;

			return 0;

		default:
			err_prefix();
			err_call((void), fprintf(stderr
						, "[cxtp::img] unsupported image format %u\n"
						, (unsigned)c_format));
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
			return 1;
	}
}

/** add the capabilities the image type itself requires.
 *
 * the dimension operand's capability is emitted with the type, exactly as the
 * validator demands it; the optional access qualifier is the OpenCL/Kernel
 * spelling and is accepted only when the caller already has Kernel.
 *
 * @return 0 on success, nonzero on failure (h_ctx->m_err set).
 * */
static aclspv_bool_t s_img_caps(
		const struct aclattr_img_marker_t*	c_marker,
		h_aclspv_ctx_t				h_ctx
		) {
	enum SpvCapability_	cap = SpvCapabilityMax;
	aclspv_bool_t		has_cap = 1;

	/** the literal operands must be in range before anything is emitted. */
	if(c_marker->m_sampled > 2
			|| c_marker->m_arrayed > 1
			|| c_marker->m_ms > 1
			|| c_marker->m_depth > 2
			|| (c_marker->m_access != ACLATTR_IMG_ACCESS_NONE
				&& c_marker->m_access > 2)) {
		err_puts("[cxtp::img] an image type operand is out of range");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	switch(c_marker->m_dim) {
		case 0:	/** 1D */
			cap = c_marker->m_sampled == 2
				? SpvCapabilityImage1D
				: SpvCapabilitySampled1D;
			break;

		case 1:	/** 2D */
		case 2:	/** 3D */
			has_cap = 0;
			break;

		case 3:	/** Cube */
			cap = SpvCapabilityShader;
			break;

		case 4:	/** Rect */
			cap = c_marker->m_sampled == 2
				? SpvCapabilityImageRect
				: SpvCapabilitySampledRect;
			break;

		case 5:	/** Buffer */
			cap = c_marker->m_sampled == 2
				? SpvCapabilityImageBuffer
				: SpvCapabilitySampledBuffer;
			break;

		case 6:	/** SubpassData */
			cap = SpvCapabilityInputAttachment;
			break;

		case 4173:	/** TileImageDataEXT */
			ae2f_ifezerr(aclctx_add_extension_by_flag_cursor(
						h_ctx, "SPV_EXT_shader_tile_image", c_marker->m_cur))
				return 1;

			cap = SpvCapabilityTileImageColorReadAccessEXT;
			break;

		default:
			err_prefix();
			err_call((void), fprintf(stderr
						, "[cxtp::img] unsupported image dim %u\n"
						, (unsigned)c_marker->m_dim));
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
			return 1;
	}

	if(has_cap) {
		ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
					h_ctx, cap, c_marker->m_cur))
			return 1;
	}

	/** a multisampled STORAGE image needs its own capability. */
	if(c_marker->m_sampled == 2 && c_marker->m_ms) {
		ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
					h_ctx, SpvCapabilityStorageImageMultisample
					, c_marker->m_cur))
			return 1;
	}

	if(s_img_format_cap(c_marker->m_format, c_marker->m_cur, h_ctx))
		return 1;

	/** the access qualifier is the Kernel spelling: it is not a capability
	 * this lane adds implicitly, because doing so would choose a memory model
	 * the caller did not. */
	if(c_marker->m_access != ACLATTR_IMG_ACCESS_NONE) {
		unless(aclspv_chck_capability_from_ctx(h_ctx, SpvCapabilityKernel)) {
			const char MSG[] =
				"[cxtp::img] an access qualifier needs the Kernel "
				"capability";

			acldiag_config_cursor(h_ctx, c_marker->m_cur
					, ACLSPV_DIAG_CODE_NOIMPL_CAPABILITY
					, MSG, (aclspv_wrd_t)(sizeof(MSG) - 1u));
			return 1;
		}
	}

	return 0;
}

/** find an identical image type. the whole node is compared field by field:
 * the type identity is the sampled type and every literal operand. */
static aclspv_id_t s_find_img(
		const aclty_t* ae2f_restrict	c_tar,
		h_aclspv_ctx_t			h_ctx
		) {
	aclspv_wrd_t i;

	for(i = h_ctx->m_num_type_uniques; i --> 0;) {
		const aclty_t* const ae2f_restrict P
			= &__get_type_uniques(h_ctx)[i];

		if(P->m_class != ACLTY_IMG)
			continue;

		if(P->m_info.m_img.m_sampled_type != c_tar->m_info.m_img.m_sampled_type
				|| P->m_info.m_img.m_dim != c_tar->m_info.m_img.m_dim
				|| P->m_info.m_img.m_depth != c_tar->m_info.m_img.m_depth
				|| P->m_info.m_img.m_arrayed != c_tar->m_info.m_img.m_arrayed
				|| P->m_info.m_img.m_ms != c_tar->m_info.m_img.m_ms
				|| P->m_info.m_img.m_sampled != c_tar->m_info.m_img.m_sampled
				|| P->m_info.m_img.m_format != c_tar->m_info.m_img.m_format
				|| P->m_info.m_img.m_access != c_tar->m_info.m_img.m_access)
			continue;

		return P->m_id;
	}

	return 0;
}

/** find the module's sampler type: it has no operands, so there is one. */
static aclspv_id_t s_find_sampler(h_aclspv_ctx_t h_ctx) {
	aclspv_wrd_t i;

	for(i = h_ctx->m_num_type_uniques; i --> 0;) {
		const aclty_t* const ae2f_restrict P
			= &__get_type_uniques(h_ctx)[i];

		if(P->m_class == ACLTY_SAMPLER)
			return P->m_id;
	}

	return 0;
}

/** find the sampled image (or the VME image) of one image type. */
static aclspv_id_t s_find_sampled_img(
		const aclty_id_t	c_img,
		const aclspv_bool_t	c_vme,
		h_aclspv_ctx_t		h_ctx
		) {
	aclspv_wrd_t i;

	for(i = h_ctx->m_num_type_uniques; i --> 0;) {
		const aclty_t* const ae2f_restrict P
			= &__get_type_uniques(h_ctx)[i];

		if(P->m_class == ACLTY_SAMPLED_IMG
				&& P->m_info.m_sampled_img.m_img == c_img
				&& P->m_info.m_sampled_img.m_vme == c_vme)
			return P->m_id;
	}

	return 0;
}

/** validate and add the capabilities an OpenCL image type needs. */
static aclspv_bool_t s_img_caps_cl(
		const struct aclattr_img_marker_t*	c_marker,
		h_aclspv_ctx_t				h_ctx
		) {
	/** OpenCL has 1D, 2D and 3D images.  Cube, Rect, Buffer, SubpassData and
	 * the vendor tile dimensions are shader-only.  Arrayed content is 1D or
	 * 2D only. */
	if(c_marker->m_dim > 2
			|| c_marker->m_arrayed > 1
			|| (c_marker->m_arrayed && c_marker->m_dim == 2)
			|| c_marker->m_depth > 2
			|| c_marker->m_ms > 1
			|| c_marker->m_sampled != 0
			|| c_marker->m_format != 0) {
		err_puts("[cxtp::img] an OpenCL image type operand is out of range");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	/** OpenCL C names every image access mode. */
	if(c_marker->m_access == ACLATTR_IMG_ACCESS_NONE
			|| c_marker->m_access > 2) {
		err_puts("[cxtp::img] an OpenCL image needs an access qualifier");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
				h_ctx, SpvCapabilityImageBasic, c_marker->m_cur))
		return 1;

	/** 1D images need Sampled1D; 2D and 3D are covered by ImageBasic. */
	if(c_marker->m_dim == 0) {
		ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
					h_ctx, SpvCapabilitySampled1D, c_marker->m_cur))
			return 1;
	}

	return 0;
}

/** find an identical OpenCL image type. */
static aclspv_id_t s_find_img_cl(
		const aclty_t* ae2f_restrict	c_tar,
		h_aclspv_ctx_t			h_ctx
		) {
	aclspv_wrd_t i;

	for(i = h_ctx->m_num_type_uniques; i --> 0;) {
		const aclty_t* const ae2f_restrict P
			= &__get_type_uniques(h_ctx)[i];

		if(P->m_class != ACLTY_IMG_CL)
			continue;

		if(P->m_info.m_img_cl.m_sampled_type
					!= c_tar->m_info.m_img_cl.m_sampled_type
				|| P->m_info.m_img_cl.m_dim
					!= c_tar->m_info.m_img_cl.m_dim
				|| P->m_info.m_img_cl.m_depth
					!= c_tar->m_info.m_img_cl.m_depth
				|| P->m_info.m_img_cl.m_arrayed
					!= c_tar->m_info.m_img_cl.m_arrayed
				|| P->m_info.m_img_cl.m_ms
					!= c_tar->m_info.m_img_cl.m_ms
				|| P->m_info.m_img_cl.m_access
					!= c_tar->m_info.m_img_cl.m_access)
			continue;

		return P->m_id;
	}

	return 0;
}

aclspv_id_t aclty_mk_img(
		const struct aclattr_img_marker_t*	c_marker,
		const aclty_id_t			c_sampled_type,
		h_aclspv_ctx_t				h_ctx
		) {
	aclty_t		TAR;
	aclty_id_t	SAMPLED;
	aclspv_id_t	FOUND;
	struct __ret	ID;

	aclctx_err_check(h_ctx)
		return 0;

	ae2f_ifezerr(c_marker) {
		err_puts("[cxtp::img] no image marker");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 0;
	}

	/** the sampled type must exist before the image type references it. */
	SAMPLED = aclty_mk_default(c_sampled_type, h_ctx);

	ae2f_ifezerr(SAMPLED) {
		err_puts("[cxtp::img] no sampled type");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 0;
	}

	if(s_img_caps(c_marker, h_ctx))
		return 0;

	aclmemzero(&TAR, sizeof(TAR));

	TAR.m_class				= ACLTY_IMG;
	TAR.m_info.m_img.m_sampled_type	= SAMPLED;
	TAR.m_info.m_img.m_dim		= c_marker->m_dim;
	TAR.m_info.m_img.m_depth		= c_marker->m_depth;
	TAR.m_info.m_img.m_arrayed		= c_marker->m_arrayed;
	TAR.m_info.m_img.m_ms			= c_marker->m_ms;
	TAR.m_info.m_img.m_sampled		= c_marker->m_sampled;
	TAR.m_info.m_img.m_format		= c_marker->m_format;
	TAR.m_info.m_img.m_access		= c_marker->m_access;

	/** abstract: an image is a value, never storage. */
	TAR.m_alignof		= 0;
	TAR.m_sizeof.m_id	= 0;
	aclconst_specsz_set_wrd(&TAR.m_sizeof, 0);
	TAR.m_field0		|= ACLTY_FIELD0_NOPOD;

	FOUND = s_find_img(&TAR, h_ctx);
	if(FOUND)
		return FOUND;

	ID = s_ret_new(h_ctx, &TAR, 0, 1);

	ae2f_ifezerr(ID.m_id)
		return 0;

	unless(ID.m_isfirst)
		return ID.m_id;

	if(c_marker->m_access != ACLATTR_IMG_ACCESS_NONE) {
		ae2f_ifezerr(h_ctx->m_count.m_types = aclutil_emitx_10(
					&h_ctx->m_section.m_types
					, h_ctx->m_count.m_types
					, SpvOpTypeImage
					, aclty_type_id(ID.m_id, h_ctx)
					, aclty_type_id(SAMPLED, h_ctx)
					, c_marker->m_dim
					, c_marker->m_depth
					, c_marker->m_arrayed
					, c_marker->m_ms
					, c_marker->m_sampled
					, c_marker->m_format
					, c_marker->m_access))
			return 0;
	} else {
		ae2f_ifezerr(h_ctx->m_count.m_types = aclutil_emitx_9(
					&h_ctx->m_section.m_types
					, h_ctx->m_count.m_types
					, SpvOpTypeImage
					, aclty_type_id(ID.m_id, h_ctx)
					, aclty_type_id(SAMPLED, h_ctx)
					, c_marker->m_dim
					, c_marker->m_depth
					, c_marker->m_arrayed
					, c_marker->m_ms
					, c_marker->m_sampled
					, c_marker->m_format))
			return 0;
	}

	return ID.m_id;
}

aclspv_id_t aclty_mk_img_cl(
		const struct aclattr_img_marker_t*	c_marker,
		h_aclspv_ctx_t				h_ctx
		) {
	aclty_t		TAR;
	aclty_id_t	SAMPLED;
	aclspv_id_t	FOUND;
	struct __ret	ID;

	aclctx_err_check(h_ctx)
		return 0;

	ae2f_ifezerr(c_marker) {
		err_puts("[cxtp::img] no image marker");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 0;
	}

	if(s_img_caps_cl(c_marker, h_ctx))
		return 0;

	/** OpenCL images always sample void: the image format is described by
	 * the kernel signature and the access qualifier, not the type. */
	SAMPLED = aclty_mk_default(ACLSPV_ID_VOID, h_ctx);

	ae2f_ifezerr(SAMPLED) {
		err_puts("[cxtp::img] no void sampled type");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 0;
	}

	aclmemzero(&TAR, sizeof(TAR));

	TAR.m_class				= ACLTY_IMG_CL;
	TAR.m_info.m_img_cl.m_sampled_type	= SAMPLED;
	TAR.m_info.m_img_cl.m_dim		= c_marker->m_dim;
	TAR.m_info.m_img_cl.m_depth		= c_marker->m_depth;
	TAR.m_info.m_img_cl.m_arrayed		= c_marker->m_arrayed;
	TAR.m_info.m_img_cl.m_ms		= 0;
	TAR.m_info.m_img_cl.m_access		= c_marker->m_access;

	/** abstract: an image is a value, never storage. */
	TAR.m_alignof		= 0;
	TAR.m_sizeof.m_id	= 0;
	aclconst_specsz_set_wrd(&TAR.m_sizeof, 0);
	TAR.m_field0		|= ACLTY_FIELD0_NOPOD;

	FOUND = s_find_img_cl(&TAR, h_ctx);
	if(FOUND)
		return FOUND;

	ID = s_ret_new(h_ctx, &TAR, 0, 1);

	ae2f_ifezerr(ID.m_id)
		return 0;

	unless(ID.m_isfirst)
		return ID.m_id;

	ae2f_ifezerr(h_ctx->m_count.m_types = aclutil_emitx_10(
				&h_ctx->m_section.m_types
				, h_ctx->m_count.m_types
				, SpvOpTypeImage
				, aclty_type_id(ID.m_id, h_ctx)
				, aclty_type_id(SAMPLED, h_ctx)
				, c_marker->m_dim
				, c_marker->m_depth
				, c_marker->m_arrayed
				, 0		/** MS */
				, 0		/** Sampled */
				, 0		/** Format: Unknown */
				, c_marker->m_access))
		return 0;

	return ID.m_id;
}

aclspv_id_t aclty_mk_sampler(h_aclspv_ctx_t h_ctx) {
	aclty_t		TAR;
	aclspv_id_t	FOUND;
	struct __ret	ID;

	aclctx_err_check(h_ctx)
		return 0;

	FOUND = s_find_sampler(h_ctx);
	if(FOUND)
		return FOUND;

	aclmemzero(&TAR, sizeof(TAR));

	TAR.m_class		= ACLTY_SAMPLER;

	TAR.m_alignof		= 0;
	TAR.m_sizeof.m_id	= 0;
	aclconst_specsz_set_wrd(&TAR.m_sizeof, 0);
	TAR.m_field0		|= ACLTY_FIELD0_NOPOD;

	ID = s_ret_new(h_ctx, &TAR, 0, 1);

	ae2f_ifezerr(ID.m_id)
		return 0;

	unless(ID.m_isfirst)
		return ID.m_id;

	/** OpTypeSampler: [op|2][result id]. */
	ae2f_ifezerr(h_ctx->m_count.m_types = aclutil_emitx_2(
				&h_ctx->m_section.m_types
				, h_ctx->m_count.m_types
				, SpvOpTypeSampler
				, aclty_type_id(ID.m_id, h_ctx)))
		return 0;

	return ID.m_id;
}

ae2f_ccpure aclspv_bool_t aclty_is_opaque_resource(
		const aclty_id_t	c,
		const h_aclspv_ctx_t	h_ctx
		) {
	aclty_t* ae2f_restrict p;

	if(!c || c < ACLSPV_ID_END)
		return 0;

	p = aclty_find(c, h_ctx);

	return p
		? (aclspv_bool_t)(p->m_class == ACLTY_IMG
				|| p->m_class == ACLTY_IMG_CL
				|| p->m_class == ACLTY_SAMPLER
				|| p->m_class == ACLTY_SAMPLED_IMG
				|| p->m_class == ACLTY_ACCEL)
		: 0;
}

static aclspv_id_t s_mk_wrapped_img(
		const aclty_id_t	c_img,
		const aclspv_bool_t	c_vme,
		h_aclspv_ctx_t		h_ctx
		) {
	aclty_t		TAR;
	aclspv_id_t	FOUND;
	struct __ret	ID;

	aclctx_err_check(h_ctx)
		return 0;

	ae2f_ifezerr(c_img) {
		err_puts("[cxtp::img] no image type for the wrapped image");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 0;
	}

	FOUND = s_find_sampled_img(c_img, c_vme, h_ctx);
	if(FOUND)
		return FOUND;

	aclmemzero(&TAR, sizeof(TAR));

	TAR.m_class				= ACLTY_SAMPLED_IMG;
	TAR.m_info.m_sampled_img.m_img	= c_img;
	TAR.m_info.m_sampled_img.m_vme	= c_vme;

	TAR.m_alignof		= 0;
	TAR.m_sizeof.m_id	= 0;
	aclconst_specsz_set_wrd(&TAR.m_sizeof, 0);
	TAR.m_field0		|= ACLTY_FIELD0_NOPOD;

	ID = s_ret_new(h_ctx, &TAR, 0, 1);

	ae2f_ifezerr(ID.m_id)
		return 0;

	unless(ID.m_isfirst)
		return ID.m_id;

	if(c_vme) {
#if	__ACLSPV_SUPPORT_INTEL
		/** OpTypeVmeImageINTEL: [op|3][result id][image type]. the Intel
		 * VME image is a vendor type: the caller declares its extension and
		 * capability. */
		ae2f_ifezerr(h_ctx->m_count.m_types = aclutil_emitx_3(
					&h_ctx->m_section.m_types
					, h_ctx->m_count.m_types
					, SpvOpTypeVmeImageINTEL
					, aclty_type_id(ID.m_id, h_ctx)
					, aclty_type_id(c_img, h_ctx)))
			return 0;
#else
		/* unreachable: only aclty_mk_vme_img passes a nonzero c_vme, and that
		 * function is not built when the Intel lane is off. */
		return 0;
#endif
	} else {
		/** OpTypeSampledImage: [op|3][result id][image type]. */
		ae2f_ifezerr(h_ctx->m_count.m_types = aclutil_emitx_3(
					&h_ctx->m_section.m_types
					, h_ctx->m_count.m_types
					, SpvOpTypeSampledImage
					, aclty_type_id(ID.m_id, h_ctx)
					, aclty_type_id(c_img, h_ctx)))
			return 0;
	}

	return ID.m_id;
}

aclspv_id_t aclty_mk_sampled_img(
		const aclty_id_t	c_img,
		h_aclspv_ctx_t		h_ctx
		) {
	return s_mk_wrapped_img(c_img, 0, h_ctx);
}

#if	__ACLSPV_SUPPORT_INTEL
aclspv_id_t aclty_mk_vme_img(
		const aclty_id_t	c_img,
		CXCursor		c_cur,
		h_aclspv_ctx_t		h_ctx
		) {
	/** the lane has to be built in AND enabled for this context. the scratch
	 * context carries no user declarations: skip the vendor check there and run
	 * it again on the module context. */
	if(aclctx_vendor_require_cursor(h_ctx
						, (aclspv_wrd_t)ACLSPV_CTX_FLAG0_VENDOR_INTEL
						, c_cur))
		return 0;

	if(!h_ctx->m_usrcfg.m_is_slave) {
		unless(aclspv_chck_extension_from_ctx(
					h_ctx, "SPV_INTEL_device_side_avc_motion_estimation")) {
			const char MSG[] =
				"[cxtp::img] SPV_INTEL_device_side_avc_motion_estimation was not declared";

			acldiag_config_cursor(h_ctx, c_cur
					, ACLSPV_DIAG_CODE_NOIMPL_EXTENSION
					, MSG, (aclspv_wrd_t)(sizeof(MSG) - 1u));
			return 0;
		}

		unless(aclspv_chck_capability_from_ctx(
					h_ctx, SpvCapabilitySubgroupAvcMotionEstimationINTEL)) {
			const char MSG[] =
				"[cxtp::img] SubgroupAvcMotionEstimationINTEL was not declared";

			acldiag_config_cursor(h_ctx, c_cur
					, ACLSPV_DIAG_CODE_NOIMPL_CAPABILITY
					, MSG, (aclspv_wrd_t)(sizeof(MSG) - 1u));
			return 0;
		}
	}

	return s_mk_wrapped_img(c_img, 1, h_ctx);
}
#endif	/* __ACLSPV_SUPPORT_INTEL */
