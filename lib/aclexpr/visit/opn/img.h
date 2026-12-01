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

#ifndef	aclexpr_visit_opn_img_h
#define	aclexpr_visit_opn_img_h

#include "../../op.h"
#include "../api.h"

#include <aclutil/scale.h>
#include <util/visitfromroot.h>
#include <aclutil/wrdemit.h>
#include <aclutil/emitx.h>
#include <aclutil/builtin.h>
#include <aclctx/extension.h>
#include <aclctx/capability.h>

#include <aclexpr/carve.h>

#include <aclty.h>
#include <aclmem.h>
#include <aclctx/err.h>
#include <util/log.h>

#include <stdio.h>

/** what operand 0 of the instruction is. */
enum S_IMG_OP0_ {
	S_IMG_OP0_IMAGE,
	S_IMG_OP0_SAMPLED,
	/** OpImageSparseTexelsResident: the operand is a residency code, not an
	 * image. */
	S_IMG_OP0_RESIDENCY,
	/** the EXT attachment reads have no image operand at all. */
	S_IMG_OP0_NONE
};

/** the `ImageOperands` bits this lane can spell. the literal is a 32-bit
 * mask; the optional operands follow it in SPIR-V bit order. */
enum S_IMG_MASK_ {
	S_IMG_MASK_BIAS		= 0x0001,
	S_IMG_MASK_LOD		= 0x0002,
	S_IMG_MASK_GRAD		= 0x0004,
	S_IMG_MASK_CONSTOFFSET	= 0x0008,
	S_IMG_MASK_OFFSET	= 0x0010,
	S_IMG_MASK_CONSTOFFSETS	= 0x0020,
	S_IMG_MASK_SAMPLE	= 0x0040,
	S_IMG_MASK_MINLOD	= 0x0080,
	S_IMG_MASK_SIGNEXTEND	= 0x1000,
	S_IMG_MASK_ZEROEXTEND	= 0x2000,

	S_IMG_MASK_SUPPORTED	= S_IMG_MASK_BIAS
				| S_IMG_MASK_LOD
				| S_IMG_MASK_GRAD
				| S_IMG_MASK_CONSTOFFSET
				| S_IMG_MASK_OFFSET
				| S_IMG_MASK_CONSTOFFSETS
				| S_IMG_MASK_SAMPLE
				| S_IMG_MASK_MINLOD
				| S_IMG_MASK_SIGNEXTEND
				| S_IMG_MASK_ZEROEXTEND
};

/** one `aclspv_img_*` builtin's argument shape. */
struct s_img {
	/** the builtin's spelling, matched as a PREFIX. */
	const char*	m_name;
	enum SpvOp_	m_op;
	/** fixed value operands, NOT counting the mask or its operands. */
	aclspv_wrd_t	m_nval;
	/** S_IMG_OP0_. */
	aclspv_wrd_t	m_op0;
	/** 1 when the call carries a mask word + its optional operands. */
	aclspv_wrd_t	m_mask;
	/** 1 for OpImageWrite, whose call is result-less. */
	aclspv_wrd_t	m_write;
	/** 1 when the call may carry the optional trailing sample index. */
	aclspv_wrd_t	m_opt_sample;
};

/** the image builtins, longest prefix first. */
static const struct s_img S_IMG[] = {
	/** ---- vendor: NV ----
	 *
	 * every vendor lane is opt-in at build time. with `ACLSPV_SUPPORT_NV` off
	 * these names are not in the table at all, so a call to one is refused
	 * before any instruction is considered. the entries must stay ahead of the
	 * core `aclspv_img_sampled`: the names are matched as prefixes. */
#if	__ACLSPV_SUPPORT_NV
	{ "aclspv_img_sampler_addressing_mode_nv"
		, SpvOpSamplerImageAddressingModeNV, 1, S_IMG_OP0_NONE, 0, 1, 0 },
	{ "aclspv_img_sampled_from_u_nv"
		, SpvOpConvertUToSampledImageNV, 1, S_IMG_OP0_NONE, 0, 0, 0 },
	{ "aclspv_img_sampled_to_u_nv"
		, SpvOpConvertSampledImageToUNV, 1, S_IMG_OP0_NONE, 0, 0, 0 },
	{ "aclspv_img_from_u_nv"
		, SpvOpConvertUToImageNV, 1, S_IMG_OP0_NONE, 0, 0, 0 },
	{ "aclspv_img_to_u_nv"
		, SpvOpConvertImageToUNV, 1, S_IMG_OP0_NONE, 0, 0, 0 },
	{ "aclspv_img_sample_footprint_nv"
		, SpvOpImageSampleFootprintNV, 4, S_IMG_OP0_NONE, 1, 0, 0 },
#endif

	/** ---- vendor: INTEL ---- */
#if	__ACLSPV_SUPPORT_INTEL
	{ "aclspv_img_subgrp_media_blk_read_intel"
		, SpvOpSubgroupImageMediaBlockReadINTEL, 4, S_IMG_OP0_NONE, 0, 0, 0 },
	{ "aclspv_img_subgrp_media_blk_write_intel"
		, SpvOpSubgroupImageMediaBlockWriteINTEL, 5, S_IMG_OP0_NONE, 0, 1, 0 },
	{ "aclspv_img_subgrp_blk_read_intel"
		, SpvOpSubgroupImageBlockReadINTEL, 2, S_IMG_OP0_NONE, 0, 0, 0 },
	{ "aclspv_img_subgrp_blk_write_intel"
		, SpvOpSubgroupImageBlockWriteINTEL, 3, S_IMG_OP0_NONE, 0, 1, 0 },
	{ "aclspv_vme_img"
		, SpvOpVmeImageINTEL, 1, S_IMG_OP0_NONE, 0, 0, 0 },
	{ "aclspv_img_from_handle"
		, SpvOpConvertHandleToImageINTEL, 1, S_IMG_OP0_NONE, 0, 0, 0 },
	{ "aclspv_img_sampler_from_handle"
		, SpvOpConvertHandleToSamplerINTEL, 1, S_IMG_OP0_NONE, 0, 0, 0 },
	{ "aclspv_img_sampled_from_handle"
		, SpvOpConvertHandleToSampledImageINTEL, 1, S_IMG_OP0_NONE, 0, 0, 0 },
#endif

#if	__ACLSPV_SUPPORT_QCOM
	/** ---- vendor: QCOM ----
	 *
	 * like Intel's and AMD's, QCOM is a VENDOR lane: with the build not opting
	 * into `ACLSPV_SUPPORT_QCOM` these names are not in the table at all, so a
	 * call to one is refused before any instruction is considered. */
	{ "aclspv_img_sample_weighted_qcom"
		, SpvOpImageSampleWeightedQCOM, 3, S_IMG_OP0_NONE, 0, 0, 0 },
	{ "aclspv_img_box_filter_qcom"
		, SpvOpImageBoxFilterQCOM, 3, S_IMG_OP0_NONE, 0, 0, 0 },
	{ "aclspv_img_block_match_ssd_qcom"
		, SpvOpImageBlockMatchSSDQCOM, 5, S_IMG_OP0_NONE, 0, 0, 0 },
	{ "aclspv_img_block_match_sad_qcom"
		, SpvOpImageBlockMatchSADQCOM, 5, S_IMG_OP0_NONE, 0, 0, 0 },
	{ "aclspv_img_block_match_window_ssd_qcom"
		, SpvOpImageBlockMatchWindowSSDQCOM, 5, S_IMG_OP0_NONE, 0, 0, 0 },
	{ "aclspv_img_block_match_window_sad_qcom"
		, SpvOpImageBlockMatchWindowSADQCOM, 5, S_IMG_OP0_NONE, 0, 0, 0 },
	{ "aclspv_img_block_match_gather_ssd_qcom"
		, SpvOpImageBlockMatchGatherSSDQCOM, 5, S_IMG_OP0_NONE, 0, 0, 0 },
	{ "aclspv_img_block_match_gather_sad_qcom"
		, SpvOpImageBlockMatchGatherSADQCOM, 5, S_IMG_OP0_NONE, 0, 0, 0 },
	{ "aclspv_img_vector_read_qcom"
		, SpvOpImageVectorReadQCOM, 3, S_IMG_OP0_NONE, 0, 0, 0 },
	{ "aclspv_img_vector_write_qcom"
		, SpvOpImageVectorWriteQCOM, 4, S_IMG_OP0_NONE, 0, 1, 0 },
	{ "aclspv_img_gather_qcom"
		, SpvOpImageGatherQCOM, 4, S_IMG_OP0_NONE, 1, 0, 0 },
#endif

	/** ---- EXT tile image attachment reads ---- */
	{ "aclspv_img_color_attachment_read"
		, SpvOpColorAttachmentReadEXT, 1, S_IMG_OP0_IMAGE, 0, 0, 1 },
	{ "aclspv_img_depth_attachment_read"
		, SpvOpDepthAttachmentReadEXT, 0, S_IMG_OP0_NONE, 0, 0, 1 },
	{ "aclspv_img_stencil_attachment_read"
		, SpvOpStencilAttachmentReadEXT, 0, S_IMG_OP0_NONE, 0, 0, 1 },

	/** ---- sparse image ---- */
	{ "aclspv_img_sparse_sample_proj_dref_implicit_lod"
		, SpvOpImageSparseSampleProjDrefImplicitLod, 3, S_IMG_OP0_SAMPLED, 1, 0, 0 },
	{ "aclspv_img_sparse_sample_proj_dref_explicit_lod"
		, SpvOpImageSparseSampleProjDrefExplicitLod, 3, S_IMG_OP0_SAMPLED, 1, 0, 0 },
	{ "aclspv_img_sparse_sample_proj_implicit_lod"
		, SpvOpImageSparseSampleProjImplicitLod, 2, S_IMG_OP0_SAMPLED, 1, 0, 0 },
	{ "aclspv_img_sparse_sample_proj_explicit_lod"
		, SpvOpImageSparseSampleProjExplicitLod, 2, S_IMG_OP0_SAMPLED, 1, 0, 0 },
	{ "aclspv_img_sparse_sample_dref_implicit_lod"
		, SpvOpImageSparseSampleDrefImplicitLod, 3, S_IMG_OP0_SAMPLED, 1, 0, 0 },
	{ "aclspv_img_sparse_sample_dref_explicit_lod"
		, SpvOpImageSparseSampleDrefExplicitLod, 3, S_IMG_OP0_SAMPLED, 1, 0, 0 },
	{ "aclspv_img_sparse_sample_implicit_lod"
		, SpvOpImageSparseSampleImplicitLod, 2, S_IMG_OP0_SAMPLED, 1, 0, 0 },
	{ "aclspv_img_sparse_sample_explicit_lod"
		, SpvOpImageSparseSampleExplicitLod, 2, S_IMG_OP0_SAMPLED, 1, 0, 0 },
	{ "aclspv_img_sparse_dref_gather"
		, SpvOpImageSparseDrefGather, 3, S_IMG_OP0_SAMPLED, 1, 0, 0 },
	{ "aclspv_img_sparse_fetch"
		, SpvOpImageSparseFetch, 2, S_IMG_OP0_IMAGE, 1, 0, 0 },
	{ "aclspv_img_sparse_gather"
		, SpvOpImageSparseGather, 3, S_IMG_OP0_SAMPLED, 1, 0, 0 },
	{ "aclspv_img_sparse_read"
		, SpvOpImageSparseRead, 2, S_IMG_OP0_IMAGE, 1, 0, 0 },
	{ "aclspv_img_sparse_texels_resident"
		, SpvOpImageSparseTexelsResident, 1, S_IMG_OP0_RESIDENCY, 0, 0, 0 },

	/** ---- untyped pointer access chains ---- */
	{ "aclspv_untyped_inbounds_ptr_access_chain"
		, SpvOpUntypedInBoundsPtrAccessChainKHR, 3, S_IMG_OP0_NONE, 0, 0, 0 },
	{ "aclspv_untyped_ptr_access_chain"
		, SpvOpUntypedPtrAccessChainKHR, 3, S_IMG_OP0_NONE, 0, 0, 0 },
	{ "aclspv_untyped_inbounds_access_chain"
		, SpvOpUntypedInBoundsAccessChainKHR, 2, S_IMG_OP0_NONE, 0, 0, 0 },
	{ "aclspv_untyped_access_chain"
		, SpvOpUntypedAccessChainKHR, 2, S_IMG_OP0_NONE, 0, 0, 0 },

	/** ---- ordinary image ---- */
	{ "aclspv_img_untyped_texel_pointer_ext"
		, SpvOpUntypedImageTexelPointerEXT, 3, S_IMG_OP0_IMAGE, 0, 0, 0 },
	{ "aclspv_img_texel_pointer"
		, SpvOpImageTexelPointer, 3, S_IMG_OP0_IMAGE, 0, 0, 0 },
	{ "aclspv_img_sample_proj_dref_implicit_lod"
		, SpvOpImageSampleProjDrefImplicitLod, 3, S_IMG_OP0_SAMPLED, 1, 0, 0 },
	{ "aclspv_img_sample_proj_dref_explicit_lod"
		, SpvOpImageSampleProjDrefExplicitLod, 3, S_IMG_OP0_SAMPLED, 1, 0, 0 },
	{ "aclspv_img_sample_proj_implicit_lod"
		, SpvOpImageSampleProjImplicitLod, 2, S_IMG_OP0_SAMPLED, 1, 0, 0 },
	{ "aclspv_img_sample_proj_explicit_lod"
		, SpvOpImageSampleProjExplicitLod, 2, S_IMG_OP0_SAMPLED, 1, 0, 0 },

	{ "aclspv_img_sample_dref_implicit_lod"
		, SpvOpImageSampleDrefImplicitLod, 3, S_IMG_OP0_SAMPLED, 1, 0, 0 },
	{ "aclspv_img_sample_dref_explicit_lod"
		, SpvOpImageSampleDrefExplicitLod, 3, S_IMG_OP0_SAMPLED, 1, 0, 0 },
	{ "aclspv_img_sample_implicit_lod"
		, SpvOpImageSampleImplicitLod, 2, S_IMG_OP0_SAMPLED, 1, 0, 0 },
	{ "aclspv_img_sample_explicit_lod"
		, SpvOpImageSampleExplicitLod, 2, S_IMG_OP0_SAMPLED, 1, 0, 0 },

	{ "aclspv_img_query_size_lod"
		, SpvOpImageQuerySizeLod, 2, S_IMG_OP0_IMAGE, 0, 0, 0 },
	{ "aclspv_img_query_size"
		, SpvOpImageQuerySize, 1, S_IMG_OP0_IMAGE, 0, 0, 0 },
	{ "aclspv_img_query_lod"
		, SpvOpImageQueryLod, 2, S_IMG_OP0_SAMPLED, 0, 0, 0 },
	{ "aclspv_img_query_levels"
		, SpvOpImageQueryLevels, 1, S_IMG_OP0_IMAGE, 0, 0, 0 },
	{ "aclspv_img_query_samples"
		, SpvOpImageQuerySamples, 1, S_IMG_OP0_IMAGE, 0, 0, 0 },
	{ "aclspv_img_query_format"
		, SpvOpImageQueryFormat, 1, S_IMG_OP0_IMAGE, 0, 0, 0 },
	{ "aclspv_img_query_order"
		, SpvOpImageQueryOrder, 1, S_IMG_OP0_IMAGE, 0, 0, 0 },

	{ "aclspv_img_dref_gather"
		, SpvOpImageDrefGather, 3, S_IMG_OP0_SAMPLED, 1, 0, 0 },
	{ "aclspv_img_from_sampled"
		, SpvOpImage, 1, S_IMG_OP0_SAMPLED, 0, 0, 0 },
	{ "aclspv_img_sampled"
		, SpvOpSampledImage, 2, S_IMG_OP0_IMAGE, 0, 0, 0 },
	{ "aclspv_img_fetch"
		, SpvOpImageFetch, 2, S_IMG_OP0_IMAGE, 1, 0, 0 },
	{ "aclspv_img_gather"
		, SpvOpImageGather, 3, S_IMG_OP0_SAMPLED, 1, 0, 0 },
	{ "aclspv_img_read"
		, SpvOpImageRead, 2, S_IMG_OP0_IMAGE, 1, 0, 0 },
	{ "aclspv_img_write"
		, SpvOpImageWrite, 3, S_IMG_OP0_IMAGE, 1, 1, 0 }
};

#define	S_IMG_NUM	((aclspv_wrd_t)(sizeof(S_IMG) / sizeof(S_IMG[0])))

static const struct s_img* s_img_find(const char* c_name) {
	aclspv_wrd_t i;

	ae2f_ifezerr(c_name) return 0;

	for(i = 0; i < S_IMG_NUM; ++i)
		if(aclutil_is_builtin_prefixed(c_name, S_IMG[i].m_name))
			return &S_IMG[i];

	return 0;
}

/** 1 when the instruction belongs to an opt-in vendor image lane. */
static aclspv_bool_t s_img_is_vendor_op(const enum SpvOp_ c_op) {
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
			return 1;
#endif
#if	__ACLSPV_SUPPORT_NV
		case (aclspv_wrd_t)SpvOpImageSampleFootprintNV:
		case (aclspv_wrd_t)SpvOpConvertUToImageNV:
		case (aclspv_wrd_t)SpvOpConvertImageToUNV:
		case (aclspv_wrd_t)SpvOpConvertUToSampledImageNV:
		case (aclspv_wrd_t)SpvOpConvertSampledImageToUNV:
		case (aclspv_wrd_t)SpvOpSamplerImageAddressingModeNV:
			return 1;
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
			return 1;
#endif
		default:
			return 0;
	}
}

/** the literal operands of the QCOM vector read/write instructions.
 *
 * the QCOM lane is a VENDOR one: when the build did not opt into
 * `ACLSPV_SUPPORT_QCOM` no QCOM builtin is in the table, so nothing here can
 * be a literal and the value operands sit in order. */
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

	return 0xFFFFFFFF;
}

static aclspv_wrd_t s_img_val_arg(enum SpvOp_ c_op, aclspv_wrd_t c_k) {
	if(c_op == SpvOpImageVectorWriteQCOM)
		return c_k < 2 ? c_k : c_k + 2;

	return c_k;
}
#else
static aclspv_wrd_t s_img_lit_n(ae2f_unused enum SpvOp_ c_op) {
	return 0;
}

static aclspv_wrd_t s_img_lit_arg(
		ae2f_unused enum SpvOp_ c_op,
		ae2f_unused aclspv_wrd_t c_k
		) {
	return 0xFFFFFFFF;
}

static aclspv_wrd_t s_img_val_arg(
		ae2f_unused enum SpvOp_ c_op,
		aclspv_wrd_t c_k
		) {
	return c_k;
}
#endif

/** how many optional value operands a mask carries, or 0xFFFFFFFF when a bit
 * this lane cannot spell is present. */
static aclspv_wrd_t s_img_mask_nval(aclspv_wrd_t c_mask) {
	aclspv_wrd_t n = 0;

	if(c_mask & ~(aclspv_wrd_t)S_IMG_MASK_SUPPORTED)
		return 0xFFFFFFFF;

	if(c_mask & (aclspv_wrd_t)S_IMG_MASK_BIAS) ++n;
	if(c_mask & (aclspv_wrd_t)S_IMG_MASK_LOD) ++n;
	if(c_mask & (aclspv_wrd_t)S_IMG_MASK_GRAD) n += 2;
	if(c_mask & (aclspv_wrd_t)S_IMG_MASK_CONSTOFFSET) ++n;
	if(c_mask & (aclspv_wrd_t)S_IMG_MASK_OFFSET) ++n;
	if(c_mask & (aclspv_wrd_t)S_IMG_MASK_CONSTOFFSETS) ++n;
	if(c_mask & (aclspv_wrd_t)S_IMG_MASK_SAMPLE) ++n;
	if(c_mask & (aclspv_wrd_t)S_IMG_MASK_MINLOD) ++n;

	/** SignExtend / ZeroExtend carry no operand. */
	return n;
}

/** fold the mask argument to a word. it is a CONSTANT, not a runtime value. */
static aclspv_bool_t s_img_word(
		const CXCursor			c_arg,
		aclspv_wrd_t* ae2f_restrict	r_word,
		h_aclspv_ctx_t			h_ctx
		) {
	const CXEvalResult	EVAL = clang_Cursor_Evaluate(c_arg);
	aclspv_wrd2_t		VAL;

	if(!EVAL) {
		err_puts("[visit::opn::img] an ImageOperands mask is not a constant");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
		return 1;
	}

	if(clang_EvalResult_getKind(EVAL) != CXEval_Int) {
		err_puts("[visit::opn::img] an ImageOperands mask is not an integer");
		clang_EvalResult_dispose(EVAL);
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
		return 1;
	}

	VAL = (aclspv_wrd2_t)clang_EvalResult_getAsUnsigned(EVAL);
	clang_EvalResult_dispose(EVAL);

	if(VAL > 0xFFFFFFFFu) {
		err_puts("[visit::opn::img] an ImageOperands mask does not fit in a word");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
		return 1;
	}

	*r_word = (aclspv_wrd_t)VAL;
	return 0;
}

/** `aclspv_img_*` — the SPIR-V 3.3.10 image instructions.
 *
 * the value operands are the fixed ones followed by the optional
 * ImageOperands operands, exactly as the instruction takes them. the mask is a
 * CONSTANT word and rides in the scale's meta extras, so the carve can place
 * it between the fixed and the optional operands.
 * */
ae2f_inline_f static aclexpr_visit_lbl_t aclexpr_visit_opn_img(
		const CXCursor				c_cur,
		struct aclexpr_visit_data* ae2f_restrict	rdwr_data,
		aclexpr_visit_lbl_t			c_lbl_success,
		aclexpr_visit_lbl_t			c_lbl_zero,
		aclexpr_visit_lbl_t			c_lbl_fail,
		aclexpr_visit_lbl_t			c_lbl_pass
		) {
	const struct s_img* ae2f_restrict	P;
	x_scale* ae2f_restrict			NEW_SCALE;
	aclspv_wrd_t* ae2f_restrict		VEC;
	aclspv_wrd_t				MASK = 0;
	aclspv_wrd_t				N_OPT = 0;
	aclspv_wrd_t				N_SAMPLE = 0;
	aclspv_wrd_t				N_LIT;
	aclspv_wrd_t				N_FIXED_ARG;
	aclspv_wrd_t				N_VAL;
	aclspv_wrd_t				N_ARG;
	aclspv_wrd_t				LIT[2] = { 0, 0 };
	aclspv_wrd_t				i;
	CXString				SPL;

	if(c_cur.kind != CXCursor_CallExpr)
		return c_lbl_pass;

	SPL = clang_getCursorSpelling(c_cur);
	P = s_img_find(SPL.data);
	clang_disposeString(SPL);

	unless(P)
		return c_lbl_pass;

	N_ARG = (aclspv_wrd_t)clang_Cursor_getNumArguments(c_cur);
	N_LIT = s_img_lit_n(P->m_op);
	N_FIXED_ARG = P->m_nval + N_LIT;

	if(N_ARG < N_FIXED_ARG) {
		err_prefix();
		err_call((void), fprintf(stderr
					, "[visit::opn::img] %s takes at least %u argument(s)\n"
					, P->m_name
					, (unsigned)N_FIXED_ARG));
		_aclctx_err(rdwr_data->m_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
		return c_lbl_fail;
	}

	/** QCOM's AccessShape / ImageFormat are compile-time literals. */
	for(i = 0; i < N_LIT; ++i) {
		const CXCursor ARG = clang_Cursor_getArgument(
				c_cur, (unsigned)s_img_lit_arg(P->m_op, i));

		ae2f_ifnezerr_strict(clang_Cursor_isNull(ARG)) {
			err_puts("[visit::opn::img] a literal operand is missing");
			_aclctx_err(rdwr_data->m_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
			return c_lbl_fail;
		}

		if(s_img_word(ARG, &LIT[i], rdwr_data->m_ctx))
			return c_lbl_fail;
	}

	if(P->m_mask) {
		const CXCursor MASK_ARG = clang_Cursor_getArgument(
				c_cur, (unsigned)N_FIXED_ARG);

		ae2f_ifnezerr_strict(clang_Cursor_isNull(MASK_ARG)) {
			err_puts("[visit::opn::img] the ImageOperands mask is missing");
			_aclctx_err(rdwr_data->m_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
			return c_lbl_fail;
		}

		if(s_img_word(MASK_ARG, &MASK, rdwr_data->m_ctx))
			return c_lbl_fail;

		N_OPT = s_img_mask_nval(MASK);

		ae2f_ifnezerr_strict(N_OPT == 0xFFFFFFFF) {
			err_prefix();
			err_call((void), fprintf(stderr
						, "[visit::opn::img] unsupported ImageOperands mask 0x%x\n"
						, (unsigned)MASK));
			_aclctx_err(rdwr_data->m_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
			return c_lbl_fail;
		}

		ae2f_ifnezerr_strict(
				N_ARG != (aclspv_wrd_t)(N_FIXED_ARG + 1u + N_OPT)) {
			err_prefix();
			err_call((void), fprintf(stderr
						, "[visit::opn::img] %s takes %u argument(s)\n"
						, P->m_name
						, (unsigned)(N_FIXED_ARG + 1u + N_OPT)));
			_aclctx_err(rdwr_data->m_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
			return c_lbl_fail;
		}
	} else if(P->m_opt_sample) {
		if(N_ARG == (aclspv_wrd_t)(N_FIXED_ARG + 1u))
			N_SAMPLE = 1;
		else ae2f_ifnezerr_strict(N_ARG != N_FIXED_ARG) {
			err_prefix();
			err_call((void), fprintf(stderr
						, "[visit::opn::img] %s takes %u or %u argument(s)\n"
						, P->m_name
						, (unsigned)N_FIXED_ARG
						, (unsigned)(N_FIXED_ARG + 1u)));
			_aclctx_err(rdwr_data->m_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
			return c_lbl_fail;
		}
	} else {
		ae2f_ifnezerr_strict(N_ARG != N_FIXED_ARG) {
			err_prefix();
			err_call((void), fprintf(stderr
						, "[visit::opn::img] %s takes %u argument(s)\n"
						, P->m_name
						, (unsigned)N_FIXED_ARG));
			_aclctx_err(rdwr_data->m_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
			return c_lbl_fail;
		}
	}

	N_VAL = P->m_nval + N_OPT + N_SAMPLE;

#if	__ACLSPV_SUPPORT_NV
	/** the NV addressing-mode word is a literal, not a runtime operand. */
	if(P->m_op == SpvOpSamplerImageAddressingModeNV) {
		const CXCursor ARG = clang_Cursor_getArgument(c_cur, 0);

		if(s_img_word(ARG, &MASK, rdwr_data->m_ctx))
			return c_lbl_fail;
	}
#endif

	NEW_SCALE = mk_scale_from_vec(
			&rdwr_data->m_ctx->m_body.m_bootscale
			, (aclspv_wrd_t)(aclutil_count_to_sz(
					ACLEXPR_OPBINCFG_END + N_VAL)
				+ (sizeof(aclexpr_opbincfg_extra)
					* ((size_t)N_VAL + 3u)))
			);
	ae2f_ifezerr(NEW_SCALE)
		return c_lbl_fail;

	VEC = get_buf_from_scale2(
			aclspv_wrd_t
			, &rdwr_data->m_ctx->m_body.m_bootscale
			, *NEW_SCALE);

	ae2f_ifezerr(VEC)
		return c_lbl_fail;

	VEC[ACLEXPR_OPBINCFG_NUMOPRND]		= N_VAL;
	VEC[ACLEXPR_OPBINCFG_SPECCONSTANTOP]	= (aclspv_wrd_t)P->m_op;
	VEC[ACLEXPR_OPBINCFG_RESTYID]		= 0;
	VEC[ACLEXPR_OPBINCFG_RESID]		= 0;
	VEC[ACLEXPR_OPBINCFG_OPCODE]		= ACLEXPR_OPN_IMG;

	aclmemzero(
			&VEC[ACLEXPR_OPBINCFG_END + N_VAL]
			, (aclspv_wrd_t)(sizeof(aclexpr_opbincfg_extra)
				* ((size_t)N_VAL + 3u)));

	/** the mask and the QCOM literals sit after the operand extras: meta
	 * words N_VAL, N_VAL+1 and N_VAL+2. */
	((aclexpr_opbincfg_extra* ae2f_restrict)(void*)
	 &VEC[ACLEXPR_OPBINCFG_END + N_VAL])[N_VAL].m_literal.m_wrd = MASK;

	for(i = 0; i < N_LIT; ++i)
		((aclexpr_opbincfg_extra* ae2f_restrict)(void*)
		 &VEC[ACLEXPR_OPBINCFG_END + N_VAL])[N_VAL + 1u + i]
			.m_literal.m_wrd = LIT[i];

	if(!P->m_write) {
		ae2f_ifezerr(VEC[ACLEXPR_OPBINCFG_RESTYID]
				= aclty_mk_by_cursor_default2(
					c_cur, rdwr_data->m_ctx)) {
			err_prefix();
			err_call((void), fprintf(stderr
						, "[visit::opn::img] cannot type the result of %s\n"
						, P->m_name));
			_aclctx_err(rdwr_data->m_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
			return c_lbl_fail;
		}
	}

	/** a result-only instruction (the EXT depth/stencil reads without a
	 * sample index) has no child visit to trigger the usual unwind. carve it
	 * here and hand the result to OP0_ as if it were a leaf. */
	if(!N_VAL) {
		aclspv_wrd_t		IDVAL = 0;
		aclexpr_opbincfg_extra	EXTRA;
		h_scale_t		PARENT;
		aclspv_wrd_t* ae2f_restrict PBUF;
		aclexpr_opbincfg_extra* ae2f_restrict PX;
		aclspv_wrd_t		IDX;

		aclmemzero(&EXTRA, sizeof(EXTRA));

		if(aclexpr_carve(rdwr_data, &IDVAL, &EXTRA))
			return c_lbl_fail;

		ae2f_ifezerr(IDVAL)
			return c_lbl_fail;

		del_scale_from_vec_last(&rdwr_data->m_ctx->m_body.m_bootscale);

		PARENT = get_last_scale_from_vec(
				&rdwr_data->m_ctx->m_body.m_bootscale);
		ae2f_expected_but_else(PARENT)
			return c_lbl_fail;

		PBUF = get_buf_from_scale2(
				aclspv_wrd_t
				, &rdwr_data->m_ctx->m_body.m_bootscale
				, *PARENT);
		ae2f_expected_but_else(PBUF)
			return c_lbl_fail;

		ae2f_ifnezerr_strict(!rdwr_data->m_num_cmdcounter)
			return c_lbl_fail;

		PX = (void* ae2f_restrict)(&PBUF[
				ACLEXPR_OPBINCFG_END
				+ PBUF[ACLEXPR_OPBINCFG_NUMOPRND]]);
		IDX = ((aclexpr_cmdcounterstckelm* ae2f_restrict)
				rdwr_data->m_ctx->m_body.m_cmdcountstck.m_p)
			[rdwr_data->m_num_cmdcounter - 1u].m_count_oprnd;

		PX[IDX] = EXTRA;
		rdwr_data->m_id_ret = IDVAL;

		return c_lbl_zero;
	}

	ae2f_ifnezerr_strict(s_aclmem_cgrow2(
				&rdwr_data->m_ctx->m_body.m_cmdcountstck
				, rdwr_data->m_num_cmdcounter + 1
				, sizeof(aclexpr_cmdcounterstckelm)
				, ACLSPV_COMPILE_ALLOC_FAILED_EXPR))
		return c_lbl_fail;

	(void)++rdwr_data->m_num_cmdcounter;
	((aclexpr_cmdcounterstckelm* ae2f_restrict)
	 rdwr_data->m_ctx->m_body.m_cmdcountstck.m_p)
		[rdwr_data->m_num_cmdcounter - 1].m_count_oprnd = 0;

	for(i = 0; i < P->m_nval; ++i) {
		const CXCursor ARG = clang_Cursor_getArgument(
				c_cur, (unsigned)s_img_val_arg(P->m_op, i));

		ae2f_ifnezerr_strict(clang_Cursor_isNull(ARG)) {
			err_puts("[visit::opn::img] a fixed operand is missing");
			_aclctx_err(rdwr_data->m_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
			return c_lbl_fail;
		}

		(void)aclutil_visitfromroot(ARG, aclexpr_visit, rdwr_data);

		aclctx_err_check(rdwr_data->m_ctx)
			return c_lbl_fail;
	}

	for(i = 0; i < N_OPT; ++i) {
		const CXCursor ARG = clang_Cursor_getArgument(
				c_cur, (unsigned)(N_FIXED_ARG + 1u + i));

		ae2f_ifnezerr_strict(clang_Cursor_isNull(ARG)) {
			err_puts("[visit::opn::img] an optional operand is missing");
			_aclctx_err(rdwr_data->m_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
			return c_lbl_fail;
		}

		(void)aclutil_visitfromroot(ARG, aclexpr_visit, rdwr_data);

		aclctx_err_check(rdwr_data->m_ctx)
			return c_lbl_fail;
	}

	if(N_SAMPLE) {
		const CXCursor ARG = clang_Cursor_getArgument(
				c_cur, (unsigned)N_FIXED_ARG);

		ae2f_ifnezerr_strict(clang_Cursor_isNull(ARG)) {
			err_puts("[visit::opn::img] the sample index is missing");
			_aclctx_err(rdwr_data->m_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
			return c_lbl_fail;
		}

		(void)aclutil_visitfromroot(ARG, aclexpr_visit, rdwr_data);

		aclctx_err_check(rdwr_data->m_ctx)
			return c_lbl_fail;
	}

	return c_lbl_success;
}

#endif
