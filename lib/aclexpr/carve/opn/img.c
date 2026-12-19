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

#include <aclctx/err.h>
#include <aclctx/untyped.h>
#include <aclctx/vendor.h>
#include <aclexpr/carve/util.h>

#include <aclcur/common.h>
#include <aclcur/opX.h>

#include <aclty.h>
#include <aclval.h>

#include <aclctx/capability.h>
#include <aclutil/emitx.h>
#include <aclcfg/vk.h>
#include <aclctx/extension.h>
#include <acldiag/loc.h>

#include <util/log.h>

#define	S_IMG_NONE	((aclspv_wrd_t)0xFFFFFFFFu)

/** the fixed value-operand count of one instruction, or S_IMG_NONE. */
static aclspv_wrd_t s_img_fixed(enum SpvOp_ c_op) {
	switch((aclspv_wrd_t)c_op) {
		case (aclspv_wrd_t)SpvOpSampledImage:
			return 2;

		case (aclspv_wrd_t)SpvOpImage:
			return 1;

		case (aclspv_wrd_t)SpvOpImageSampleImplicitLod:
		case (aclspv_wrd_t)SpvOpImageSampleExplicitLod:
		case (aclspv_wrd_t)SpvOpImageSampleProjImplicitLod:
		case (aclspv_wrd_t)SpvOpImageSampleProjExplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseSampleImplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseSampleExplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseSampleProjImplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseSampleProjExplicitLod:
		case (aclspv_wrd_t)SpvOpImageFetch:
		case (aclspv_wrd_t)SpvOpImageSparseFetch:
		case (aclspv_wrd_t)SpvOpImageRead:
		case (aclspv_wrd_t)SpvOpImageSparseRead:
		case (aclspv_wrd_t)SpvOpImageQueryLod:
		case (aclspv_wrd_t)SpvOpImageQuerySizeLod:
			return 2;

		case (aclspv_wrd_t)SpvOpImageSampleDrefImplicitLod:
		case (aclspv_wrd_t)SpvOpImageSampleDrefExplicitLod:
		case (aclspv_wrd_t)SpvOpImageSampleProjDrefImplicitLod:
		case (aclspv_wrd_t)SpvOpImageSampleProjDrefExplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseSampleDrefImplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseSampleDrefExplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseSampleProjDrefImplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseSampleProjDrefExplicitLod:
		case (aclspv_wrd_t)SpvOpImageGather:
		case (aclspv_wrd_t)SpvOpImageSparseGather:
		case (aclspv_wrd_t)SpvOpImageDrefGather:
		case (aclspv_wrd_t)SpvOpImageSparseDrefGather:
		case (aclspv_wrd_t)SpvOpImageWrite:
			return 3;

		case (aclspv_wrd_t)SpvOpImageQueryFormat:
		case (aclspv_wrd_t)SpvOpImageQueryOrder:
		case (aclspv_wrd_t)SpvOpImageQuerySize:
		case (aclspv_wrd_t)SpvOpImageQueryLevels:
		case (aclspv_wrd_t)SpvOpImageQuerySamples:
		case (aclspv_wrd_t)SpvOpImageSparseTexelsResident:
		case (aclspv_wrd_t)SpvOpColorAttachmentReadEXT:
			return 1;

		case (aclspv_wrd_t)SpvOpDepthAttachmentReadEXT:
		case (aclspv_wrd_t)SpvOpStencilAttachmentReadEXT:
			return 0;

#if	__ACLSPV_SUPPORT_QCOM
		case (aclspv_wrd_t)SpvOpImageSampleWeightedQCOM:
		case (aclspv_wrd_t)SpvOpImageBoxFilterQCOM:
		case (aclspv_wrd_t)SpvOpImageVectorReadQCOM:
			return 3;

		case (aclspv_wrd_t)SpvOpImageBlockMatchSSDQCOM:
		case (aclspv_wrd_t)SpvOpImageBlockMatchSADQCOM:
		case (aclspv_wrd_t)SpvOpImageBlockMatchWindowSSDQCOM:
		case (aclspv_wrd_t)SpvOpImageBlockMatchWindowSADQCOM:
		case (aclspv_wrd_t)SpvOpImageBlockMatchGatherSSDQCOM:
		case (aclspv_wrd_t)SpvOpImageBlockMatchGatherSADQCOM:
			return 5;

		case (aclspv_wrd_t)SpvOpImageVectorWriteQCOM:
		case (aclspv_wrd_t)SpvOpImageGatherQCOM:
			return 4;
#endif

#if	__ACLSPV_SUPPORT_NV
		case (aclspv_wrd_t)SpvOpImageSampleFootprintNV:
			return 4;
#endif

		case (aclspv_wrd_t)SpvOpImageTexelPointer:
		case (aclspv_wrd_t)SpvOpUntypedImageTexelPointerEXT:
		case (aclspv_wrd_t)SpvOpUntypedPtrAccessChainKHR:
		case (aclspv_wrd_t)SpvOpUntypedInBoundsPtrAccessChainKHR:
			return 3;

		case (aclspv_wrd_t)SpvOpUntypedAccessChainKHR:
		case (aclspv_wrd_t)SpvOpUntypedInBoundsAccessChainKHR:
			return 2;

#if	__ACLSPV_SUPPORT_INTEL
		case (aclspv_wrd_t)SpvOpConvertHandleToImageINTEL:
		case (aclspv_wrd_t)SpvOpConvertHandleToSamplerINTEL:
		case (aclspv_wrd_t)SpvOpConvertHandleToSampledImageINTEL:
			return 1;
#endif

#if	__ACLSPV_SUPPORT_NV
		case (aclspv_wrd_t)SpvOpConvertUToImageNV:
		case (aclspv_wrd_t)SpvOpConvertImageToUNV:
		case (aclspv_wrd_t)SpvOpConvertUToSampledImageNV:
		case (aclspv_wrd_t)SpvOpConvertSampledImageToUNV:
		case (aclspv_wrd_t)SpvOpSamplerImageAddressingModeNV:
			return 1;
#endif

#if	__ACLSPV_SUPPORT_INTEL
		case (aclspv_wrd_t)SpvOpSubgroupImageBlockReadINTEL:
			return 2;

		case (aclspv_wrd_t)SpvOpSubgroupImageBlockWriteINTEL:
			return 3;

		case (aclspv_wrd_t)SpvOpSubgroupImageMediaBlockReadINTEL:
			return 4;

		case (aclspv_wrd_t)SpvOpSubgroupImageMediaBlockWriteINTEL:
			return 5;

		case (aclspv_wrd_t)SpvOpVmeImageINTEL:
			return 1;
#endif

		default:
			return S_IMG_NONE;
	}
}

/** 1 when the instruction takes an ImageOperands mask. */
static aclspv_bool_t s_img_has_mask(enum SpvOp_ c_op) {
	switch((aclspv_wrd_t)c_op) {
		case (aclspv_wrd_t)SpvOpImageSampleImplicitLod:
		case (aclspv_wrd_t)SpvOpImageSampleExplicitLod:
		case (aclspv_wrd_t)SpvOpImageSampleDrefImplicitLod:
		case (aclspv_wrd_t)SpvOpImageSampleDrefExplicitLod:
		case (aclspv_wrd_t)SpvOpImageSampleProjImplicitLod:
		case (aclspv_wrd_t)SpvOpImageSampleProjExplicitLod:
		case (aclspv_wrd_t)SpvOpImageSampleProjDrefImplicitLod:
		case (aclspv_wrd_t)SpvOpImageSampleProjDrefExplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseSampleImplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseSampleExplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseSampleDrefImplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseSampleDrefExplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseSampleProjImplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseSampleProjExplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseSampleProjDrefImplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseSampleProjDrefExplicitLod:
		case (aclspv_wrd_t)SpvOpImageFetch:
		case (aclspv_wrd_t)SpvOpImageSparseFetch:
		case (aclspv_wrd_t)SpvOpImageGather:
		case (aclspv_wrd_t)SpvOpImageSparseGather:
		case (aclspv_wrd_t)SpvOpImageDrefGather:
		case (aclspv_wrd_t)SpvOpImageSparseDrefGather:
		case (aclspv_wrd_t)SpvOpImageRead:
		case (aclspv_wrd_t)SpvOpImageSparseRead:
		case (aclspv_wrd_t)SpvOpImageWrite:
#if	__ACLSPV_SUPPORT_QCOM
		case (aclspv_wrd_t)SpvOpImageGatherQCOM:
#endif
#if	__ACLSPV_SUPPORT_NV
		case (aclspv_wrd_t)SpvOpImageSampleFootprintNV:
#endif
			return 1;

		default:
			return 0;
	}
}

/** the pointer an image VALUE was loaded from. `OpImageTexelPointer` takes
 * the image pointer, not the loaded handle. */
static aclspv_id_t s_img_load_ptr(
		const aclspv_id_t	c_val,
		h_aclspv_ctx_t		h_ctx
		) {
	h_aclcur_t	p = aclcur_get_node(c_val, h_ctx);
	h_aclcur_t	m;

	/** the entry-point argument load is an ACLCUR_LOAD node; its register owns
	 * the interface variable address. */
	if(p && p->m_class == ACLCUR_LOAD) {
		if(p->m_d.m_load.m_addr)
			return p->m_d.m_load.m_addr;

		m = aclcur_get_node(p->m_d.m_load.m_reg, h_ctx);

		return (m && m->m_class == ACLCUR_REG)
			? aclcur_reg_box_addr(m->m_id, h_ctx)
			: 0;
	}

	unless(p && p->m_class == ACLCUR_OPX
			&& p->m_d.m_opx.m_op == SpvOpLoad)
		return 0;

	m = aclcur_get_node(p->m_d.m_opx.m_o_head, h_ctx);

	unless(m && m->m_class == ACLCUR_OPX_MBR)
		return 0;

	return m->m_d.m_opx_mbr.m_operand;
}

/** the value of an existing OpDecorate target/decoration, or 0. */
static aclspv_bool_t s_img_decor_get(
		h_aclspv_ctx_t		h_ctx,
		const aclspv_id_t	c_id,
		const aclspv_wrd_t	c_deco,
		aclspv_wrd_t* ae2f_restrict r_val
		) {
	const aclspv_wrd_t* ae2f_restrict p
		= (const aclspv_wrd_t* ae2f_restrict)
			h_ctx->m_section.m_decorate.m_p;
	aclspv_wrd_t i;

	for(i = 0; i < h_ctx->m_count.m_decorate;) {
		const aclspv_wrd_t wc = p[i] >> 16;
		const aclspv_wrd_t op = p[i] & 0xffffu;

		if(!wc)
			break;

		if(op == (aclspv_wrd_t)SpvOpDecorate && wc >= 4
				&& p[i + 1] == c_id && p[i + 2] == c_deco) {
			*r_val = p[i + 3];
			return 1;
		}

		i += wc;
	}

	return 0;
}

static aclspv_bool_t s_img_is_untyped_chain(enum SpvOp_ c_op) {
	switch((aclspv_wrd_t)c_op) {
		case (aclspv_wrd_t)SpvOpUntypedAccessChainKHR:
		case (aclspv_wrd_t)SpvOpUntypedInBoundsAccessChainKHR:
		case (aclspv_wrd_t)SpvOpUntypedPtrAccessChainKHR:
		case (aclspv_wrd_t)SpvOpUntypedInBoundsPtrAccessChainKHR:
			return 1;

		default:
			return 0;
	}
}

static aclspv_bool_t s_img_is_write(enum SpvOp_ c_op) {
	return (aclspv_bool_t)(c_op == SpvOpImageWrite
#if	__ACLSPV_SUPPORT_QCOM
			|| c_op == SpvOpImageVectorWriteQCOM
#endif
#if	__ACLSPV_SUPPORT_INTEL
			|| c_op == SpvOpSubgroupImageBlockWriteINTEL
			|| c_op == SpvOpSubgroupImageMediaBlockWriteINTEL
#endif
			);
}

/** 1 for the EXT attachment reads, whose optional trailing operand is a
 * sample index (not an ImageOperands mask). */
static aclspv_bool_t s_img_has_opt_sample(enum SpvOp_ c_op) {
	return (aclspv_bool_t)(c_op == SpvOpColorAttachmentReadEXT
			|| c_op == SpvOpDepthAttachmentReadEXT
			|| c_op == SpvOpStencilAttachmentReadEXT);
}

/** the compile-time literal operands of the QCOM vector read/write.
 *
 * the QCOM lane is a VENDOR one: with `ACLSPV_SUPPORT_QCOM` off no QCOM
 * instruction can be carved, so nothing is a literal and the value operands
 * sit in order. */
#if	__ACLSPV_SUPPORT_QCOM
static aclspv_wrd_t s_img_lit_n(enum SpvOp_ c_op) {
	if(c_op == SpvOpImageVectorReadQCOM)
		return 1;

	if(c_op == SpvOpImageVectorWriteQCOM)
		return 2;

	return 0;
}

static aclspv_wrd_t s_img_lit_arg(enum SpvOp_ c_op, aclspv_wrd_t c_k) {
	if(c_op == SpvOpImageVectorReadQCOM)
		return 3;

	if(c_op == SpvOpImageVectorWriteQCOM)
		return c_k ? 3 : 2;

	return S_IMG_NONE;
}
#else
static aclspv_wrd_t s_img_lit_n(ae2f_unused enum SpvOp_ c_op) {
	return 0;
}

static aclspv_wrd_t s_img_lit_arg(
		ae2f_unused enum SpvOp_ c_op,
		ae2f_unused aclspv_wrd_t c_k
		) {
	return S_IMG_NONE;
}
#endif

/** the literal index at instruction position `c_pos`, or S_IMG_NONE. */
static aclspv_wrd_t s_img_lit_index(enum SpvOp_ c_op, aclspv_wrd_t c_pos) {
	const aclspv_wrd_t N = s_img_lit_n(c_op);
	aclspv_wrd_t k;

	for(k = 0; k < N; ++k)
		if(s_img_lit_arg(c_op, k) == c_pos)
			return k;

	return S_IMG_NONE;
}

/** the vendor behind an instruction, as its `ACLSPV_CTX_FLAG0_` bit, or 0 when
 * the instruction is not a vendor one. */
static aclspv_wrd_t s_img_vendor_flag(enum SpvOp_ c_op) {
	switch((aclspv_wrd_t)c_op) {
#if	__ACLSPV_SUPPORT_QCOM
		case (aclspv_wrd_t)SpvOpImageSampleWeightedQCOM:
		case (aclspv_wrd_t)SpvOpImageBoxFilterQCOM:
		case (aclspv_wrd_t)SpvOpImageBlockMatchSSDQCOM:
		case (aclspv_wrd_t)SpvOpImageBlockMatchSADQCOM:
		case (aclspv_wrd_t)SpvOpImageBlockMatchWindowSSDQCOM:
		case (aclspv_wrd_t)SpvOpImageBlockMatchWindowSADQCOM:
		case (aclspv_wrd_t)SpvOpImageBlockMatchGatherSSDQCOM:
		case (aclspv_wrd_t)SpvOpImageBlockMatchGatherSADQCOM:
		case (aclspv_wrd_t)SpvOpImageVectorReadQCOM:
		case (aclspv_wrd_t)SpvOpImageVectorWriteQCOM:
		case (aclspv_wrd_t)SpvOpImageGatherQCOM:
			return (aclspv_wrd_t)ACLSPV_CTX_FLAG0_VENDOR_QCOM;
#endif

#if	__ACLSPV_SUPPORT_NV
		case (aclspv_wrd_t)SpvOpImageSampleFootprintNV:
		case (aclspv_wrd_t)SpvOpConvertUToImageNV:
		case (aclspv_wrd_t)SpvOpConvertImageToUNV:
		case (aclspv_wrd_t)SpvOpConvertUToSampledImageNV:
		case (aclspv_wrd_t)SpvOpConvertSampledImageToUNV:
		case (aclspv_wrd_t)SpvOpSamplerImageAddressingModeNV:
			return (aclspv_wrd_t)ACLSPV_CTX_FLAG0_VENDOR_NV;
#endif

#if	__ACLSPV_SUPPORT_INTEL
		case (aclspv_wrd_t)SpvOpConvertHandleToImageINTEL:
		case (aclspv_wrd_t)SpvOpConvertHandleToSamplerINTEL:
		case (aclspv_wrd_t)SpvOpConvertHandleToSampledImageINTEL:
		case (aclspv_wrd_t)SpvOpSubgroupImageBlockReadINTEL:
		case (aclspv_wrd_t)SpvOpSubgroupImageBlockWriteINTEL:
		case (aclspv_wrd_t)SpvOpSubgroupImageMediaBlockReadINTEL:
		case (aclspv_wrd_t)SpvOpSubgroupImageMediaBlockWriteINTEL:
		case (aclspv_wrd_t)SpvOpVmeImageINTEL:
			return (aclspv_wrd_t)ACLSPV_CTX_FLAG0_VENDOR_INTEL;
#endif

		default:
			return 0;
	}
}

#if	__ACLSPV_SUPPORT_QCOM || __ACLSPV_SUPPORT_NV || __ACLSPV_SUPPORT_INTEL
static aclspv_bool_t s_img_vendor_req(
		const char* ae2f_restrict	c_ext,
		const enum SpvCapability_	c_cap,
		CXCursor			c_cur,
		h_aclspv_ctx_t			h_ctx
		) {
	unless(aclspv_chck_extension_from_ctx(h_ctx, c_ext)) {
		acldiag_configcat_cursor(h_ctx, c_cur
				, ACLSPV_DIAG_CODE_NOIMPL_EXTENSION
				, "[carve::opn::img] the vendor extension was not declared: "
				, c_ext);
		return 1;
	}

	unless(aclspv_chck_capability_from_ctx(h_ctx, c_cap)) {
		const char MSG[] =
			"[carve::opn::img] a vendor capability was not declared";

		acldiag_config_cursor(h_ctx, c_cur
				, ACLSPV_DIAG_CODE_NOIMPL_CAPABILITY
				, MSG, (aclspv_wrd_t)(sizeof(MSG) - 1u));
		return 1;
	}

	return 0;
}
#endif	/* a vendor lane is built in */

static aclspv_bool_t s_img_vendor_caps(
		const enum SpvOp_	c_op,
		ae2f_unused CXCursor	c_cur,
		h_aclspv_ctx_t		h_ctx
		) {
	switch((aclspv_wrd_t)c_op) {
#if	__ACLSPV_SUPPORT_QCOM
		case (aclspv_wrd_t)SpvOpImageSampleWeightedQCOM:
			return s_img_vendor_req("SPV_QCOM_image_processing"
					, SpvCapabilityTextureSampleWeightedQCOM, c_cur, h_ctx);

		case (aclspv_wrd_t)SpvOpImageBoxFilterQCOM:
			return s_img_vendor_req("SPV_QCOM_image_processing"
					, SpvCapabilityTextureBoxFilterQCOM, c_cur, h_ctx);

		case (aclspv_wrd_t)SpvOpImageBlockMatchSSDQCOM:
		case (aclspv_wrd_t)SpvOpImageBlockMatchSADQCOM:
			return s_img_vendor_req("SPV_QCOM_image_processing"
					, SpvCapabilityTextureBlockMatchQCOM, c_cur, h_ctx);

		case (aclspv_wrd_t)SpvOpImageBlockMatchWindowSSDQCOM:
		case (aclspv_wrd_t)SpvOpImageBlockMatchWindowSADQCOM:
		case (aclspv_wrd_t)SpvOpImageBlockMatchGatherSSDQCOM:
		case (aclspv_wrd_t)SpvOpImageBlockMatchGatherSADQCOM:
			return s_img_vendor_req("SPV_QCOM_image_processing2"
					, SpvCapabilityTextureBlockMatch2QCOM, c_cur, h_ctx);

		case (aclspv_wrd_t)SpvOpImageVectorReadQCOM:
		case (aclspv_wrd_t)SpvOpImageVectorWriteQCOM:
			return s_img_vendor_req("SPV_QCOM_image_vector_read_write"
					, SpvCapabilityVectorImageOperationsQCOM, c_cur, h_ctx);

		case (aclspv_wrd_t)SpvOpImageGatherQCOM:
			unless(aclspv_chck_extension_from_ctx(
						h_ctx, "SPV_QCOM_image_processing3")) {
				const char MSG[] =
					"[carve::opn::img] SPV_QCOM_image_processing3 was not declared";

				acldiag_config_cursor(h_ctx, c_cur
						, ACLSPV_DIAG_CODE_NOIMPL_EXTENSION
						, MSG, (aclspv_wrd_t)(sizeof(MSG) - 1u));
				return 1;
			}

			unless(aclspv_chck_capability_from_ctx(
						h_ctx, SpvCapabilityImageGatherLinearQCOM)
					|| aclspv_chck_capability_from_ctx(
						h_ctx, SpvCapabilityImageGatherExtendedModesQCOM)) {
				const char MSG[] =
					"[carve::opn::img] a QCOM gather capability was not declared";

				acldiag_config_cursor(h_ctx, c_cur
						, ACLSPV_DIAG_CODE_NOIMPL_CAPABILITY
						, MSG, (aclspv_wrd_t)(sizeof(MSG) - 1u));
				return 1;
			}

			return 0;
#endif

#if	__ACLSPV_SUPPORT_NV
		case (aclspv_wrd_t)SpvOpImageSampleFootprintNV:
			return s_img_vendor_req("SPV_NV_shader_image_footprint"
					, SpvCapabilityImageFootprintNV, c_cur, h_ctx);
#endif

#if	__ACLSPV_SUPPORT_INTEL
		case (aclspv_wrd_t)SpvOpConvertHandleToImageINTEL:
		case (aclspv_wrd_t)SpvOpConvertHandleToSamplerINTEL:
		case (aclspv_wrd_t)SpvOpConvertHandleToSampledImageINTEL:
			return s_img_vendor_req("SPV_INTEL_bindless_images"
					, SpvCapabilityBindlessImagesINTEL, c_cur, h_ctx);
#endif

#if	__ACLSPV_SUPPORT_NV
		case (aclspv_wrd_t)SpvOpConvertUToImageNV:
		case (aclspv_wrd_t)SpvOpConvertImageToUNV:
		case (aclspv_wrd_t)SpvOpConvertUToSampledImageNV:
		case (aclspv_wrd_t)SpvOpConvertSampledImageToUNV:
		case (aclspv_wrd_t)SpvOpSamplerImageAddressingModeNV:
			return s_img_vendor_req("SPV_NV_bindless_texture"
					, SpvCapabilityBindlessTextureNV, c_cur, h_ctx);
#endif

#if	__ACLSPV_SUPPORT_INTEL
		case (aclspv_wrd_t)SpvOpSubgroupImageBlockReadINTEL:
		case (aclspv_wrd_t)SpvOpSubgroupImageBlockWriteINTEL:
			return s_img_vendor_req("SPV_INTEL_subgroups"
					, SpvCapabilitySubgroupImageBlockIOINTEL, c_cur, h_ctx);

		case (aclspv_wrd_t)SpvOpSubgroupImageMediaBlockReadINTEL:
		case (aclspv_wrd_t)SpvOpSubgroupImageMediaBlockWriteINTEL:
			return s_img_vendor_req("SPV_INTEL_media_block_io"
					, SpvCapabilitySubgroupImageMediaBlockIOINTEL, c_cur, h_ctx);

		case (aclspv_wrd_t)SpvOpVmeImageINTEL:
			return s_img_vendor_req("SPV_INTEL_device_side_avc_motion_estimation"
					, SpvCapabilitySubgroupAvcMotionEstimationINTEL, c_cur, h_ctx);
#endif

		default:
			err_puts("[carve::opn::img] unknown vendor image instruction");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
			return 1;
	}
}

static aclspv_bool_t s_img_is_sparse(enum SpvOp_ c_op) {
	switch((aclspv_wrd_t)c_op) {
		case (aclspv_wrd_t)SpvOpImageSparseSampleImplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseSampleExplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseSampleDrefImplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseSampleDrefExplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseSampleProjImplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseSampleProjExplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseSampleProjDrefImplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseSampleProjDrefExplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseFetch:
		case (aclspv_wrd_t)SpvOpImageSparseGather:
		case (aclspv_wrd_t)SpvOpImageSparseDrefGather:
		case (aclspv_wrd_t)SpvOpImageSparseTexelsResident:
		case (aclspv_wrd_t)SpvOpImageSparseRead:
			return 1;

		default:
			return 0;
	}
}

/** 1 when operand 0 is the sampled image, 0 when it is the image. */
static aclspv_bool_t	s_img_op0_sampled(enum SpvOp_ c_op) {
	switch((aclspv_wrd_t)c_op) {
		case (aclspv_wrd_t)SpvOpImage:
		case (aclspv_wrd_t)SpvOpImageSampleImplicitLod:
		case (aclspv_wrd_t)SpvOpImageSampleExplicitLod:
		case (aclspv_wrd_t)SpvOpImageSampleDrefImplicitLod:
		case (aclspv_wrd_t)SpvOpImageSampleDrefExplicitLod:
		case (aclspv_wrd_t)SpvOpImageSampleProjImplicitLod:
		case (aclspv_wrd_t)SpvOpImageSampleProjExplicitLod:
		case (aclspv_wrd_t)SpvOpImageSampleProjDrefImplicitLod:
		case (aclspv_wrd_t)SpvOpImageSampleProjDrefExplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseSampleImplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseSampleExplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseSampleDrefImplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseSampleDrefExplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseSampleProjImplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseSampleProjExplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseSampleProjDrefImplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseSampleProjDrefExplicitLod:
		case (aclspv_wrd_t)SpvOpImageGather:
		case (aclspv_wrd_t)SpvOpImageSparseGather:
		case (aclspv_wrd_t)SpvOpImageDrefGather:
		case (aclspv_wrd_t)SpvOpImageSparseDrefGather:
		case (aclspv_wrd_t)SpvOpImageQueryLod:
			return 1;

		default:
			return 0;
	}
}

/** how many optional value operands the mask carries, or S_IMG_NONE. */
static aclspv_wrd_t s_img_mask_nval(aclspv_wrd_t c_mask) {
	aclspv_wrd_t n = 0;
	const aclspv_wrd_t SUPPORTED = 0x0001u | 0x0002u | 0x0004u | 0x0008u
		| 0x0010u | 0x0020u | 0x0040u | 0x0080u | 0x1000u | 0x2000u;

	if(c_mask & ~SUPPORTED)
		return S_IMG_NONE;

	if(c_mask & 0x0001u) ++n;	/** Bias */
	if(c_mask & 0x0002u) ++n;	/** Lod */
	if(c_mask & 0x0004u) n += 2;	/** Grad */
	if(c_mask & 0x0008u) ++n;	/** ConstOffset */
	if(c_mask & 0x0010u) ++n;	/** Offset */
	if(c_mask & 0x0020u) ++n;	/** ConstOffsets */
	if(c_mask & 0x0040u) ++n;	/** Sample */
	if(c_mask & 0x0080u) ++n;	/** MinLod */

	return n;
}

/** add the capabilities the instruction and its mask require at USE time.
 *
 * the image TYPE's own capabilities were emitted with the type; these are the
 * instruction's. the C-shape validation the validator owns (coordinate arity,
 * result width, Lod/Grad legality, ...) is deliberately left to it.
 *
 * @return 0 on success, nonzero on failure (h_ctx->m_err set).
 * */
static aclspv_bool_t s_img_caps(
		const enum SpvOp_	c_op,
		const aclty_id_t	c_ty0,
		const aclspv_wrd_t	c_mask,
		CXCursor		c_cur,
		h_aclspv_ctx_t		h_ctx
		) {
	aclty_t* ae2f_restrict p0;
	aclty_t* ae2f_restrict pimg;
	aclspv_wrd_t sampled;
	aclspv_wrd_t format;
	aclspv_wrd_t vendor;

	/** TexelsResident has no image operand: its operand is the residency
	 * code. it is the only sparse instruction outside the image shapes. */
	if(c_op == SpvOpImageSparseTexelsResident) {
		ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
					h_ctx, SpvCapabilitySparseResidency, c_cur))
			return 1;

		return 0;
	}

	/** the depth/stencil attachment reads carry no image operand at all. */
	if(c_op == SpvOpDepthAttachmentReadEXT) {
		ae2f_ifezerr(aclctx_add_extension_by_flag_cursor(
					h_ctx, "SPV_EXT_shader_tile_image", c_cur))
			return 1;

		ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
					h_ctx, SpvCapabilityTileImageDepthReadAccessEXT, c_cur))
			return 1;

		return 0;
	}

	if(c_op == SpvOpStencilAttachmentReadEXT) {
		ae2f_ifezerr(aclctx_add_extension_by_flag_cursor(
					h_ctx, "SPV_EXT_shader_tile_image", c_cur))
			return 1;

		ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
					h_ctx, SpvCapabilityTileImageStencilReadAccessEXT, c_cur))
			return 1;

		return 0;
	}

	if(s_img_is_sparse(c_op)) {
		ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
					h_ctx, SpvCapabilitySparseResidency, c_cur))
			return 1;
	}

	/** a vendor instruction's operand shape is the validator's to judge; the
	 * vendor extension and capability are the caller's to declare. The lane
	 * itself has to be built in AND enabled in the context. */
	vendor = s_img_vendor_flag(c_op);

	if(vendor) {
		if(aclctx_vendor_require_cursor(h_ctx, vendor, c_cur))
			return 1;

		return s_img_vendor_caps(c_op, c_cur, h_ctx);
	}

	/** the untyped texel pointer's first operand is an untyped pointer, not
	 * an image; its caps are added here before the image-shape walk. */
	if(c_op == SpvOpUntypedImageTexelPointerEXT) {
		ae2f_ifezerr(aclctx_add_extension_by_flag_cursor(
					h_ctx, "SPV_KHR_untyped_pointers", c_cur))
			return 1;

		ae2f_ifezerr(aclctx_add_extension_by_flag_cursor(
					h_ctx, "SPV_EXT_descriptor_heap", c_cur))
			return 1;

		ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
					h_ctx, SpvCapabilityUntypedPointersKHR, c_cur))
			return 1;

		ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
					h_ctx, SpvCapabilityDescriptorHeapEXT, c_cur))
			return 1;

		if(!h_ctx->m_usrcfg.m_is_slave
				&& aclcfg_vk_descriptor_heap(h_ctx, c_cur))
			return 1;

		return 0;
	}

	p0 = aclty_find(c_ty0, h_ctx);
	ae2f_ifezerr(p0) {
		err_puts("[carve::opn::img] the first operand has no type");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	if(p0->m_class == ACLTY_SAMPLED_IMG) {
		pimg = aclty_find(p0->m_info.m_sampled_img.m_img, h_ctx);

		ae2f_ifezerr(pimg) {
			err_puts("[carve::opn::img] the sampled image has no image type");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
			return 1;
		}
	} else {
		pimg = p0;
	}

	unless(pimg->m_class == ACLTY_IMG) {
		err_puts("[carve::opn::img] the first operand is not an image or sampled image");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	sampled	= pimg->m_info.m_img.m_sampled;
	format	= pimg->m_info.m_img.m_format;

	switch((aclspv_wrd_t)c_op) {
		case (aclspv_wrd_t)SpvOpImageSampleImplicitLod:
		case (aclspv_wrd_t)SpvOpImageSampleExplicitLod:
		case (aclspv_wrd_t)SpvOpImageSampleDrefImplicitLod:
		case (aclspv_wrd_t)SpvOpImageSampleDrefExplicitLod:
		case (aclspv_wrd_t)SpvOpImageSampleProjImplicitLod:
		case (aclspv_wrd_t)SpvOpImageSampleProjExplicitLod:
		case (aclspv_wrd_t)SpvOpImageSampleProjDrefImplicitLod:
		case (aclspv_wrd_t)SpvOpImageSampleProjDrefExplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseSampleImplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseSampleExplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseSampleDrefImplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseSampleDrefExplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseSampleProjImplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseSampleProjExplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseSampleProjDrefImplicitLod:
		case (aclspv_wrd_t)SpvOpImageSparseSampleProjDrefExplicitLod:
		case (aclspv_wrd_t)SpvOpImageGather:
		case (aclspv_wrd_t)SpvOpImageSparseGather:
		case (aclspv_wrd_t)SpvOpImageDrefGather:
		case (aclspv_wrd_t)SpvOpImageSparseDrefGather:
			unless(p0->m_class == ACLTY_SAMPLED_IMG) {
				err_puts("[carve::opn::img] a sampling instruction needs a sampled image");
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
				return 1;
			}

			ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
					h_ctx, SpvCapabilityShader, c_cur))
				return 1;

			break;

		case (aclspv_wrd_t)SpvOpImageFetch:
		case (aclspv_wrd_t)SpvOpImageSparseFetch:
			unless(p0->m_class == ACLTY_IMG) {
				err_puts("[carve::opn::img] OpImageFetch needs an image");
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
				return 1;
			}

			unless(sampled == 1) {
				err_puts("[carve::opn::img] OpImageFetch needs a sampled image type");
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
				return 1;
			}

			break;

		case (aclspv_wrd_t)SpvOpImageRead:
		case (aclspv_wrd_t)SpvOpImageSparseRead:
			unless(p0->m_class == ACLTY_IMG) {
				err_puts("[carve::opn::img] OpImageRead needs an image");
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
				return 1;
			}

			unless(sampled == 0 || sampled == 2) {
				err_puts("[carve::opn::img] OpImageRead needs a storage image type");
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
				return 1;
			}

			if(sampled == 2 && !format) {
				ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
					h_ctx, SpvCapabilityStorageImageReadWithoutFormat, c_cur))
					return 1;
			}

			break;

		case (aclspv_wrd_t)SpvOpImageWrite:
			unless(p0->m_class == ACLTY_IMG) {
				err_puts("[carve::opn::img] OpImageWrite needs an image");
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
				return 1;
			}

			unless(sampled == 0 || sampled == 2) {
				err_puts("[carve::opn::img] OpImageWrite needs a storage image type");
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
				return 1;
			}

			if(sampled == 2 && !format) {
				ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
					h_ctx, SpvCapabilityStorageImageWriteWithoutFormat, c_cur))
					return 1;
			}

			break;

		case (aclspv_wrd_t)SpvOpImageQueryLod:
			unless(p0->m_class == ACLTY_SAMPLED_IMG) {
				err_puts("[carve::opn::img] OpImageQueryLod needs a sampled image");
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
				return 1;
			}

			ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
					h_ctx, SpvCapabilityImageQuery, c_cur))
				return 1;

			break;

		case (aclspv_wrd_t)SpvOpImageQuerySizeLod:
		case (aclspv_wrd_t)SpvOpImageQuerySize:
		case (aclspv_wrd_t)SpvOpImageQueryLevels:
		case (aclspv_wrd_t)SpvOpImageQuerySamples:
			unless(p0->m_class == ACLTY_IMG) {
				err_puts("[carve::opn::img] an image query needs an image");
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
				return 1;
			}

			ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
					h_ctx, SpvCapabilityImageQuery, c_cur))
				return 1;

			break;

		case (aclspv_wrd_t)SpvOpImageQueryFormat:
		case (aclspv_wrd_t)SpvOpImageQueryOrder:
			unless(p0->m_class == ACLTY_IMG) {
				err_puts("[carve::opn::img] an image format query needs an image");
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
				return 1;
			}

			unless(aclspv_chck_capability_from_ctx(
						h_ctx, SpvCapabilityKernel)) {
				const char MSG[] =
					"[carve::opn::img] OpImageQueryFormat/Order "
					"needs the Kernel capability";

				acldiag_config_cursor(h_ctx, c_cur
						, ACLSPV_DIAG_CODE_NOIMPL_CAPABILITY
						, MSG, (aclspv_wrd_t)(sizeof(MSG) - 1u));
				return 1;
			}

			break;

		case (aclspv_wrd_t)SpvOpColorAttachmentReadEXT:
			unless(p0->m_class == ACLTY_IMG) {
				err_puts("[carve::opn::img] OpColorAttachmentReadEXT needs an image");
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
				return 1;
			}

			unless(p0->m_info.m_img.m_dim == 4173) {
				err_puts("[carve::opn::img] a color attachment read needs Dim=TileImageDataEXT");
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
				return 1;
			}

			ae2f_ifezerr(aclctx_add_extension_by_flag_cursor(
					h_ctx, "SPV_EXT_shader_tile_image", c_cur))
				return 1;

			ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
					h_ctx, SpvCapabilityTileImageColorReadAccessEXT, c_cur))
				return 1;

			break;

		case (aclspv_wrd_t)SpvOpSampledImage:
			unless(p0->m_class == ACLTY_IMG) {
				err_puts("[carve::opn::img] OpSampledImage needs an image");
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
				return 1;
			}

			break;

		case (aclspv_wrd_t)SpvOpImage:
			unless(p0->m_class == ACLTY_SAMPLED_IMG) {
				err_puts("[carve::opn::img] OpImage needs a sampled image");
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
				return 1;
			}

			break;

		case (aclspv_wrd_t)SpvOpImageTexelPointer:
			unless(p0->m_class == ACLTY_IMG) {
				err_puts("[carve::opn::img] OpImageTexelPointer needs an image");
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
				return 1;
			}

			break;

		default:
			err_puts("[carve::opn::img] unknown image instruction");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
			return 1;
	}

	/** mask-only capabilities. */
	if(c_mask & (0x0010u | 0x0020u)) {	/** Offset | ConstOffsets */
		ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
					h_ctx, SpvCapabilityImageGatherExtended, c_cur))
			return 1;
	}

	if(c_mask & 0x0080u) {	/** MinLod */
		ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
					h_ctx, SpvCapabilityMinLod, c_cur))
			return 1;
	}

	if(c_mask & 0x0001u) {	/** Bias */
		ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
					h_ctx, SpvCapabilityShader, c_cur))
			return 1;
	}

	return 0;
}

/** the sparse image result is a two-member struct: residency code first,
 * value second. the value's own shape is the validator's to judge. */
static aclspv_bool_t s_img_sparse_result_ok(
		const aclty_id_t	c_ty,
		h_aclspv_ctx_t		h_ctx
		) {
	aclty_t* ae2f_restrict p = aclty_find(c_ty, h_ctx);
	aclty_t* ae2f_restrict m0;

	unless(p && p->m_class == ACLTY_STRUCT) {
		err_puts("[carve::opn::img] a sparse result must be a struct");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	unless(p->m_info.m_struct.m_num_mbr == 2) {
		err_puts("[carve::opn::img] a sparse result needs exactly two members");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	m0 = aclty_get_struct_mbr(p, 0, h_ctx);

	unless(m0 && m0->m_info.m_struct_mbr.m_id_mbr == ACLSPV_ID_U32) {
		err_puts("[carve::opn::img] the sparse residency member must be u32");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	return 0;
}

aclspv_bool_t aclexpr_carve_opn_img(
		struct aclexpr_visit_data	ae2fcc_arg_sarr_restrict(rdwr_data, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_prv_idval, 1),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_prv_extra, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + __ACLSPV_MAX_OPRND),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_lst_extra, __ACLSPV_MAX_OPRND + 1),
		ae2f_unused acltrl_t		ae2fcc_arg_sarr_restrict(r_ltrl, 1)
		) {
	const h_aclspv_ctx_t	CTX = CTX(rdwr_data);
	const aclspv_wrd_t	NUM_VAL
		= rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_NUMOPRND];
	const enum SpvOp_	OP
		= (enum SpvOp_)rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_SPECCONSTANTOP];
	const aclty_id_t	TY_RES
		= rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID];
	aclty_id_t		TY_ACTUAL;
	const aclspv_wrd_t	N_FIXED = s_img_fixed(OP);
	const aclspv_bool_t	HAS_MASK = s_img_has_mask(OP);
	const aclspv_bool_t	IS_WRITE = s_img_is_write(OP);
	const aclspv_wrd_t	MASK
		= HAS_MASK ? rdwr_lst_extra[NUM_VAL].m_literal.m_wrd : 0;
	const aclty_id_t	TY0 = rdwr_lst_extra[0].m_type_original;
	const aclty_t* ae2f_restrict p_texel;
	aclspv_id_t		IMG_PTR = 0;
	aclspv_id_t		TEXEL_IMG = 0;
	aclspv_wrd_t		N_OPT;
	aclspv_id_t		OUT[__ACLSPV_MAX_OPRND];
	unsigned char		IS_VAL[__ACLSPV_MAX_OPRND];
	aclspv_wrd_t		n_out = 0;
	aclspv_wrd_t		i;
	aclspv_id_t		ID;

	ae2f_ifnezerr_strict(N_FIXED == S_IMG_NONE) {
		err_puts("[carve::opn::img] unknown image instruction");
		_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
		return ACLEXPR_CARVE_NO;
	}

#if	__ACLSPV_SUPPORT_NV
	/** OpSamplerImageAddressingModeNV is a module-scope directive, not a
	 * function instruction. its literal rides in the meta word. */
	if(OP == SpvOpSamplerImageAddressingModeNV) {
		const aclspv_wrd_t WIDTH = rdwr_lst_extra[NUM_VAL].m_literal.m_wrd;

		if(s_img_vendor_caps(OP, rdwr_lst_extra[0].m_cursor, CTX))
			return ACLEXPR_CARVE_NO;

		if(CTX->m_count.m_memmodel) {
			err_puts("[carve::opn::img] the NV addressing mode is already declared");
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
			return ACLEXPR_CARVE_NO;
		}

		ae2f_ifezerr(CTX->m_count.m_memmodel = aclutil_emitx_2(
					&CTX->m_section.m_memmodel
					, CTX->m_count.m_memmodel
					, SpvOpSamplerImageAddressingModeNV
					, WIDTH)) {
			err_puts("[carve::opn::img] the NV addressing mode could not be emitted");
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
			return ACLEXPR_CARVE_NO;
		}

		*rdwr_prv_idval = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END];
		*rdwr_prv_extra = rdwr_lst_extra[0];
		rdwr_prv_extra->m_type_original = ACLSPV_ID_VOID;
		rdwr_prv_extra->m_mask_literal = ACLTRL_MASK_RT;
		rdwr_prv_extra->m_state0
			|= (aclspv_wrd_t)ACLEXPR_OPCFGX_STATE0_NOPURE;

		return ACLEXPR_CARVE_OK;
	}
#endif

	unless(NUM_VAL >= N_FIXED) {
		err_puts("[carve::opn::img] malformed operand count");
		_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
		return ACLEXPR_CARVE_NO;
	}

	/** the untyped access chains: Base Type, Base, [Element,] Index.
	 * the result is an untyped pointer; its use-site data type is the type the
	 * single index selects from the base data type. */
	if(s_img_is_untyped_chain(OP)) {
		const aclspv_bool_t IS_PTR_CHAIN = (aclspv_bool_t)(
				OP == SpvOpUntypedPtrAccessChainKHR
				|| OP == SpvOpUntypedInBoundsPtrAccessChainKHR);
		const aclspv_id_t BASE = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END];
		const aclty_id_t BASE_TY = rdwr_lst_extra[0].m_type_original;
		const aclspv_wrd_t IDX_K = IS_PTR_CHAIN ? 2u : 1u;
		const aclspv_id_t IDX = rdwr_lst_scale_buf[
			ACLEXPR_OPBINCFG_END + IDX_K];
		const aclty_t* ae2f_restrict p_base = aclty_find(BASE_TY, CTX);
		aclty_id_t BASE_DT;
		aclty_id_t RES_DT = 0;
		aclty_t* ae2f_restrict p_dt;
		aclspv_wrd_t n = 0;

		if(!CTX->m_usrcfg.m_is_slave
				&& aclcfg_vk_untyped_pointers(CTX, rdwr_lst_extra[0].m_cursor))
			return ACLEXPR_CARVE_NO;

		unless(p_base && p_base->m_class == ACLTY_UNTYPED_PTR) {
			err_puts("[carve::opn::img] an untyped chain needs an untyped pointer base");
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
			return ACLEXPR_CARVE_NO;
		}

		BASE_DT = aclctx_untyped_dt_get(CTX, BASE);

		if(!BASE_DT) {
			CXCursor CUR = rdwr_lst_extra[0].m_cursor;
			CXCursor REF = clang_Cursor_isNull(CUR)
				? CUR : clang_getCursorReferenced(CUR);

			if(!clang_Cursor_isNull(REF))
				CUR = REF;

			BASE_DT = aclty_mk_untyped_data_by_cursor(
					CUR, clang_getCursorType(CUR), CTX);
		}

		ae2f_ifezerr(BASE_DT) {
			err_puts("[carve::opn::img] an untyped chain base has no data type");
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
			return ACLEXPR_CARVE_NO;
		}

		p_dt = aclty_find(BASE_DT, CTX);

		ae2f_ifezerr(p_dt) {
			err_puts("[carve::opn::img] an untyped chain base type is missing");
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
			return ACLEXPR_CARVE_NO;
		}

		switch(p_dt->m_class) {
			case ACLTY_ARR:
				RES_DT = p_dt->m_info.m_arr.m_type;
				break;

			case ACLTY_VEC:
				RES_DT = p_dt->m_info.m_vec.m_type;
				break;

			case ACLTY_STRUCT:
				{
					const aclspv_wrd_t K = rdwr_lst_extra[IDX_K]
						.m_mask_literal & (aclspv_wrd_t)ACLTRL_LTRL
						? rdwr_lst_extra[IDX_K]
							.m_literal.m_wrd
						: 0xFFFFFFFFu;
					aclty_t* ae2f_restrict m
						= K == 0xFFFFFFFFu
						? 0 : aclty_get_struct_mbr(p_dt, K, CTX);

					unless(m) {
						err_puts("[carve::opn::img] an untyped struct chain needs a constant member index");
						_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
						return ACLEXPR_CARVE_NO;
					}

					RES_DT = m->m_info.m_struct_mbr.m_id_mbr;
				}
				break;

			case ACLTY_RESERVED:
			case ACLTY_FN:
			case ACLTY_FN_ARG:
			case ACLTY_MAT:
			case ACLTY_PTR:
			case ACLTY_UNTYPED_PTR:
			case ACLTY_STRUCT_MBR:
			case ACLTY_DCR:
			case ACLTY_NBAR:
			case ACLTY_EVENT:
			case ACLTY_ACCEL:
			case ACLTY_IMG:
			case ACLTY_IMG_CL:
			case ACLTY_SAMPLER:
			case ACLTY_SAMPLED_IMG:
			default:
				err_puts("[carve::opn::img] an untyped chain base is not indexable");
				_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
				return ACLEXPR_CARVE_NO;
		}

		TY_ACTUAL = aclty_mk_untyped_ptr(
				p_base->m_info.m_untyped_ptr.m_storage
					, rdwr_lst_extra[0].m_cursor, CTX);

		ae2f_ifezerr(TY_ACTUAL) {
			err_puts("[carve::opn::img] an untyped chain result type could not be made");
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
			return ACLEXPR_CARVE_NO;
		}

		if(IS_PTR_CHAIN) {
			const aclconst_specsz SZ = p_dt->m_class == ACLTY_ARR
				? aclty_getsize(p_dt->m_info.m_arr.m_type, CTX)
				: (p_dt->m_class == ACLTY_STRUCT
					? aclty_getsize(BASE_DT, CTX)
					: aclty_getsize(p_dt->m_info.m_vec.m_type, CTX));
			aclspv_wrd_t OLD = 0;

			unless(p_dt->m_class == ACLTY_ARR
					|| p_dt->m_class == ACLTY_STRUCT
					|| p_dt->m_class == ACLTY_VEC) {
				err_puts("[carve::opn::img] a ptr access chain bases on an aggregate");
				_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
				return ACLEXPR_CARVE_NO;
			}

			unless(!SZ.m_id && SZ.m_lit.m_wrd) {
				err_puts("[carve::opn::img] a ptr access chain needs a literal ArrayStride");
				_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
				return ACLEXPR_CARVE_NO;
			}

			/** conservative: the grammar has the opcode, but the installed
			 * validator refuses an in-bounds pointer chain over a LOGICAL
			 * untyped pointer. reject it before emitting an invalid module;
			 * revisit when the toolchain supports the combination. */
			if(OP == SpvOpUntypedInBoundsPtrAccessChainKHR) {
				err_puts("[carve::opn::img] the in-bounds untyped ptr chain is not supported");
				_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
				return ACLEXPR_CARVE_NO;
			}

			/** OpTypeUntypedPointerKHR is identified by storage class alone:
			 * its ArrayStride belongs to the TYPE, not to this value. two
			 * chains in one storage class with different strides cannot share
			 * that type, so the second stride is a hard rejection. */
			if(s_img_decor_get(CTX, TY_ACTUAL
						, (aclspv_wrd_t)SpvDecorationArrayStride, &OLD)
					&& OLD != SZ.m_lit.m_wrd) {
				err_puts("[carve::opn::img] one untyped pointer type already has another stride");
				_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
				return ACLEXPR_CARVE_NO;
			}

			if(!OLD) {
				ae2f_ifezerr(CTX->m_count.m_decorate = aclutil_emitx_4(
							&CTX->m_section.m_decorate
							, CTX->m_count.m_decorate
							, SpvOpDecorate
							, TY_ACTUAL
							, SpvDecorationArrayStride
							, SZ.m_lit.m_wrd)) {
					_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
					return ACLEXPR_CARVE_NO;
				}
			}

			ae2f_ifezerr(aclctx_add_extension_by_flag_cursor(
						CTX, "SPV_KHR_variable_pointers"
						, rdwr_lst_extra[0].m_cursor))
				return ACLEXPR_CARVE_NO;

			ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
						CTX
						, p_base->m_info.m_untyped_ptr.m_storage
							== SpvStorageClassStorageBuffer
						? SpvCapabilityVariablePointersStorageBuffer
						: SpvCapabilityVariablePointers
						, rdwr_lst_extra[0].m_cursor))
				return ACLEXPR_CARVE_NO;
		}

		OUT[n] = BASE_DT;
		IS_VAL[n] = 0;
		++n;
		OUT[n] = BASE;
		IS_VAL[n] = 1;
		++n;

		if(IS_PTR_CHAIN) {
			OUT[n] = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + 1u];
			IS_VAL[n] = 1;
			++n;
		}

		OUT[n] = IDX;
		IS_VAL[n] = 1;
		++n;

		ae2f_ifezerr(ID = aclcur_cfg_img(
					OP, TY_ACTUAL, OUT, n, IS_VAL, CTX)) {
			err_puts("[carve::opn::img] the untyped chain instruction failed");
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
			return ACLEXPR_CARVE_NO;
		}

		if(aclctx_untyped_dt_set(CTX, ID, RES_DT)) {
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
			return ACLEXPR_CARVE_NO;
		}

		*rdwr_prv_idval = ID;
		*rdwr_prv_extra = rdwr_lst_extra[0];
		rdwr_prv_extra->m_type_original = TY_ACTUAL;
		rdwr_prv_extra->m_mask_literal = 0;
		rdwr_prv_extra->m_state0
			|= (aclspv_wrd_t)ACLEXPR_OPCFGX_STATE0_NOPURE;

		return ACLEXPR_CARVE_OK;
	}

	N_OPT = (aclspv_wrd_t)(NUM_VAL - N_FIXED);

	if(HAS_MASK) {
		const aclspv_wrd_t EXPECT
			= s_img_mask_nval(MASK);

		ae2f_ifnezerr_strict(EXPECT == S_IMG_NONE
				|| EXPECT != N_OPT) {
			err_puts("[carve::opn::img] malformed ImageOperands operand count");
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
			return ACLEXPR_CARVE_NO;
		}
	} else if(N_OPT) {
		/** the EXT attachment reads take one optional SAMPLE index instead
		 * of an ImageOperands mask. */
		unless(s_img_has_opt_sample(OP) && N_OPT == 1u) {
			err_puts("[carve::opn::img] the instruction takes no ImageOperands");
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
			return ACLEXPR_CARVE_NO;
		}
	}

	/** a vendor instruction's operand shape is the validator's; the vendor
	 * extension/capability check is in s_img_caps. */
	if(s_img_vendor_flag(OP)) {
		/* no class contract */
	}
	/** the depth/stencil attachment reads have no image operand. */
	else if(OP == SpvOpDepthAttachmentReadEXT || OP == SpvOpStencilAttachmentReadEXT) {
		/* the validator owns the result type; the operand, when present, is
		 * the optional sample index. */
	}
	/** TexelsResident is the one sparse instruction without an image: its
	 * operand is a u32 residency code and its result is bool. */
	else if(OP == SpvOpImageSparseTexelsResident) {
		unless(TY0 == ACLSPV_ID_U32) {
			err_puts("[carve::opn::img] TexelsResident needs a u32 residency code");
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
			return ACLEXPR_CARVE_NO;
		}

		unless(TY_RES == ACLSPV_ID_BOOL) {
			err_puts("[carve::opn::img] TexelsResident returns bool");
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
			return ACLEXPR_CARVE_NO;
		}
	} else if(OP == SpvOpUntypedImageTexelPointerEXT) {
		const aclty_t* ae2f_restrict p0 = aclty_find(TY0, CTX);

		unless(p0 && p0->m_class == ACLTY_UNTYPED_PTR) {
			err_puts("[carve::opn::img] the first operand is not an untyped pointer");
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
			return ACLEXPR_CARVE_NO;
		}
	} else {
		const aclty_t* ae2f_restrict p0 = aclty_find(TY0, CTX);

		ae2f_ifezerr(p0) {
			err_puts("[carve::opn::img] the first operand has no type");
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
			return ACLEXPR_CARVE_NO;
		}

		if(s_img_op0_sampled(OP)) {
			unless(p0->m_class == ACLTY_SAMPLED_IMG) {
				err_puts("[carve::opn::img] the first operand is not a sampled image");
				_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
				return ACLEXPR_CARVE_NO;
			}
		} else {
			unless(p0->m_class == ACLTY_IMG) {
				err_puts("[carve::opn::img] the first operand is not an image");
				_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
				return ACLEXPR_CARVE_NO;
			}
		}
	}

	/** the two pure type conversions have a second operand / result that must
	 * agree with the image type exactly. */
	if(OP == SpvOpSampledImage) {
		const aclty_t* ae2f_restrict p_smp
			= aclty_find(rdwr_lst_extra[1].m_type_original, CTX);
		const aclty_t* ae2f_restrict p_res = aclty_find(TY_RES, CTX);

		unless(p_smp && p_smp->m_class == ACLTY_SAMPLER) {
			err_puts("[carve::opn::img] the second operand is not a sampler");
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
			return ACLEXPR_CARVE_NO;
		}

		unless(p_res && p_res->m_class == ACLTY_SAMPLED_IMG
				&& p_res->m_info.m_sampled_img.m_img == TY0) {
			err_puts("[carve::opn::img] the sampled-image result does not wrap the image");
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
			return ACLEXPR_CARVE_NO;
		}
	}
	else if(OP == SpvOpImage) {
		const aclty_t* ae2f_restrict p_si = aclty_find(TY0, CTX);
		const aclty_t* ae2f_restrict p_res = aclty_find(TY_RES, CTX);

		unless(p_si && p_si->m_class == ACLTY_SAMPLED_IMG) {
			err_puts("[carve::opn::img] OpImage needs a sampled image");
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
			return ACLEXPR_CARVE_NO;
		}

		unless(p_res && p_res->m_class == ACLTY_IMG
				&& p_res->m_type_id == p_si->m_info.m_sampled_img.m_img) {
			err_puts("[carve::opn::img] the image result does not match the sampled image");
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
			return ACLEXPR_CARVE_NO;
		}
	}
	else if(IS_WRITE) {
		unless(!TY_RES) {
			err_puts("[carve::opn::img] OpImageWrite has no result type");
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
			return ACLEXPR_CARVE_NO;
		}
	}
	else {
		ae2f_ifezerr(TY_RES) {
			err_puts("[carve::opn::img] no result type");
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
			return ACLEXPR_CARVE_NO;
		}
	}

	/** every sparse image form except TexelsResident returns the two-member
	 * residency struct. */
	if(s_img_is_sparse(OP) && OP != SpvOpImageSparseTexelsResident) {
		if(s_img_sparse_result_ok(TY_RES, CTX))
			return ACLEXPR_CARVE_NO;
	}

	TY_ACTUAL = TY_RES;

	if(s_img_caps(OP, TY0, MASK, rdwr_lst_extra[0].m_cursor, CTX))
		return ACLEXPR_CARVE_NO;

#if	__ACLSPV_SUPPORT_QCOM
	/** QCOM weighted sampling decorates the WEIGHTS SOURCE, which may be a
	 * struct-member access chain. the variable decoration is emitted by the
	 * entry-point argument path; when the operand was loaded through a chain,
	 * the validator also wants the chain's pointer id decorated. */
	if(OP == SpvOpImageSampleWeightedQCOM) {
		const aclspv_id_t W = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + 2u];
		const aclspv_id_t P = s_img_load_ptr(W, CTX);
		aclspv_wrd_t OLD = 0;

		if(P && !s_img_decor_get(CTX, P
					, (aclspv_wrd_t)SpvDecorationWeightTextureQCOM
					, &OLD)) {
			ae2f_ifezerr(CTX->m_count.m_decorate = aclutil_emitx_3(
						&CTX->m_section.m_decorate
						, CTX->m_count.m_decorate
						, SpvOpDecorate
						, P
						, SpvDecorationWeightTextureQCOM)) {
				_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
				return ACLEXPR_CARVE_NO;
			}
		}
	}
#endif

	/** the texel-pointer instructions return a pointer in the Image storage
	 * class. the typed form names the sampled type; the untyped EXT form also
	 * carries the image type as an explicit operand. */
	if(OP == SpvOpImageTexelPointer || OP == SpvOpUntypedImageTexelPointerEXT) {
		if(OP == SpvOpImageTexelPointer) {
			p_texel = aclty_find(TY0, CTX);

			ae2f_ifezerr(p_texel) {
				err_puts("[carve::opn::img] the texel pointer image has no type");
				_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
				return ACLEXPR_CARVE_NO;
			}

			TY_ACTUAL = aclty_mk_ptr(
					p_texel->m_info.m_img.m_sampled_type
					, SpvStorageClassImage
					, CTX);

			IMG_PTR = s_img_load_ptr(
					rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END], CTX);

			ae2f_ifezerr(IMG_PTR) {
				err_puts("[carve::opn::img] a texel pointer needs an image variable");
				_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
				return ACLEXPR_CARVE_NO;
			}
		} else {
			/** the untyped pointer's TYPE carries only the storage class.
			 * its data type is the value-level side table; fall back to the
			 * declaration's aclspv_img marker for older values. */
			CXCursor CUR = rdwr_lst_extra[0].m_cursor;
			CXCursor REF = clang_Cursor_isNull(CUR)
				? CUR : clang_getCursorReferenced(CUR);

			TEXEL_IMG = aclctx_untyped_dt_get(
					CTX, rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END]);

			if(!TEXEL_IMG) {
				if(!clang_Cursor_isNull(REF))
					CUR = REF;

				TEXEL_IMG = aclty_mk_img_by_cursor(
						CUR, clang_getCursorType(CUR), CTX);
			}

			ae2f_ifezerr(TEXEL_IMG) {
				err_puts("[carve::opn::img] the untyped texel pointer has no image type");
				_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
				return ACLEXPR_CARVE_NO;
			}

			{
				const aclty_t* ae2f_restrict p_img
					= aclty_find(TEXEL_IMG, CTX);

				unless(p_img && p_img->m_class == ACLTY_IMG) {
					err_puts("[carve::opn::img] the untyped texel pointer data type is not an image");
					_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
					return ACLEXPR_CARVE_NO;
				}
			}

			TY_ACTUAL = aclty_mk_untyped_ptr(
					SpvStorageClassImage
						, rdwr_lst_extra[0].m_cursor, CTX);

			OUT[n_out] = TEXEL_IMG;
			IS_VAL[n_out] = 0;
			++n_out;
		}

		ae2f_ifezerr(TY_ACTUAL) {
			err_puts("[carve::opn::img] the texel pointer type could not be made");
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
			return ACLEXPR_CARVE_NO;
		}
	}
#if	__ACLSPV_SUPPORT_INTEL
	/** OpVmeImageINTEL's first operand is the IMAGE TYPE the VME image wraps,
	 * not a value. the result type carries it. */
	if(OP == SpvOpVmeImageINTEL) {
		const aclty_t* ae2f_restrict p_res
			= aclty_find(TY_RES, CTX);

		unless(p_res && p_res->m_class == ACLTY_SAMPLED_IMG
				&& p_res->m_info.m_sampled_img.m_vme) {
			err_puts("[carve::opn::img] OpVmeImageINTEL needs a VME image result");
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
			return ACLEXPR_CARVE_NO;
		}

		OUT[n_out] = p_res->m_info.m_sampled_img.m_img;
		IS_VAL[n_out] = 0;
		++n_out;
	}
#endif

	/** fixed values and QCOM's compile-time literals, interleaved in
	 * instruction order; then the mask literal, then the optional values. */
	{
		const aclspv_wrd_t N_LIT = s_img_lit_n(OP);
		aclspv_wrd_t v = 0;

		for(i = 0; i < N_FIXED + N_LIT; ++i) {
			const aclspv_wrd_t LK = s_img_lit_index(OP, i);

			if(LK != S_IMG_NONE) {
				OUT[n_out] = rdwr_lst_extra[NUM_VAL + 1u + LK]
					.m_literal.m_wrd;
				IS_VAL[n_out] = 0;
			} else {
				OUT[n_out] = rdwr_lst_scale_buf[
					ACLEXPR_OPBINCFG_END + v];
				IS_VAL[n_out] = 1;
				++v;
			}

			++n_out;
		}
	}

	if(OP == SpvOpImageTexelPointer) {
		OUT[0] = IMG_PTR;
	}

	if(HAS_MASK) {
		OUT[n_out] = MASK;
		IS_VAL[n_out] = 0;
		++n_out;
	}

	for(i = N_FIXED; i < NUM_VAL; ++i) {
		OUT[n_out] = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + i];
		IS_VAL[n_out] = 1;
		++n_out;
	}

	ae2f_ifezerr(ID = aclcur_cfg_img(
				OP
				, IS_WRITE ? 0 : TY_ACTUAL
				, OUT
				, n_out
				, IS_VAL
				, CTX)) {
		err_puts("[carve::opn::img] the image instruction failed");
		_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
		return ACLEXPR_CARVE_NO;
	}

	/** the untyped texel pointer points at the image's sampled type. record
	 * it so the atomics lane can recover the pointee from the value id. */
	if(OP == SpvOpUntypedImageTexelPointerEXT) {
		const aclty_t* ae2f_restrict p_img
			= aclty_find(TEXEL_IMG, CTX);


		if(p_img && p_img->m_class == ACLTY_IMG
				&& aclctx_untyped_dt_set(
					CTX, ID, p_img->m_info.m_img.m_sampled_type))
			return ACLEXPR_CARVE_NO;
	}

	if(IS_WRITE) {
		/** a write has no result: hand back the TEXEL's shape as a void
		 * expression, like the atomic store lane does. the texel is the last
		 * FIXED operand, not the last operand: optional ImageOperands may
		 * follow it. */
		*rdwr_prv_idval = rdwr_lst_scale_buf[
			ACLEXPR_OPBINCFG_END + N_FIXED - 1u];
		*rdwr_prv_extra = rdwr_lst_extra[N_FIXED - 1u];
		rdwr_prv_extra->m_type_original = ACLSPV_ID_VOID;
		rdwr_prv_extra->m_mask_literal = ACLTRL_MASK_RT;
	} else {
		*rdwr_prv_idval = ID;
		*rdwr_prv_extra = rdwr_lst_extra[0];
		rdwr_prv_extra->m_type_original = TY_ACTUAL;
		rdwr_prv_extra->m_mask_literal = 0;
	}

	rdwr_prv_extra->m_state0
		|= (aclspv_wrd_t)ACLEXPR_OPCFGX_STATE0_NOPURE;

	return ACLEXPR_CARVE_OK;
}
