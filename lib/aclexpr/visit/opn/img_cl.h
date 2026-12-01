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

#ifndef	aclexpr_visit_opn_img_cl_h
#define	aclexpr_visit_opn_img_cl_h

#include "../../op.h"
#include "../api.h"
#include "./img.h"

#include <aclutil/scale.h>
#include <util/visitfromroot.h>
#include <aclutil/wrdemit.h>
#include <aclutil/emitx.h>
#include <aclutil/builtin.h>

#include <aclty.h>
#include <aclmem.h>
#include <aclctx/err.h>
#include <util/log.h>

#include <string.h>

/** the image instructions an OpenCL image supports so far.  The OpenCL image
 * type has Sampled=0 and an access qualifier, so read/write and the size /
 * format queries are the core set; sampling and sparse forms stay in the
 * Vulkan lane. */
struct s_img_cl {
	const char*	m_name;
	enum SpvOp_	m_op;
	aclspv_wrd_t	m_nval;
	aclspv_bool_t	m_mask;
	aclspv_bool_t	m_write;
};

static const struct s_img_cl S_IMG_CL[] = {
	{ "aclspv_img_query_size_lod",	SpvOpImageQuerySizeLod,	2, 0, 0 },
	{ "aclspv_img_query_size",	SpvOpImageQuerySize,	1, 0, 0 },
	{ "aclspv_img_query_levels",	SpvOpImageQueryLevels,	1, 0, 0 },
	{ "aclspv_img_query_format",	SpvOpImageQueryFormat,	1, 0, 0 },
	{ "aclspv_img_query_order",	SpvOpImageQueryOrder,	1, 0, 0 },
	{ "aclspv_img_from_sampled",	SpvOpImage,		1, 0, 0 },
	{ "aclspv_img_sampled",		SpvOpSampledImage,	2, 0, 0 },
	{ "aclspv_img_sample_explicit_lod", SpvOpImageSampleExplicitLod, 2, 1, 0 },
	{ "aclspv_img_read",		SpvOpImageRead,		2, 1, 0 },
	{ "aclspv_img_write",		SpvOpImageWrite,	3, 1, 1 }
};

#define	S_IMG_CL_NUM	((aclspv_wrd_t)(sizeof(S_IMG_CL) / sizeof(S_IMG_CL[0])))

static const struct s_img_cl* s_img_cl_find(const char* c_name) {
	aclspv_wrd_t i;

	ae2f_ifezerr(c_name) return 0;

	/** exact match: the CL lane has no vendor suffixed spellings, and a
	 * prefix match would accept `aclspv_img_query_size_lod` as QuerySize. */
	for(i = 0; i < S_IMG_CL_NUM; ++i)
		if(!strcmp(c_name, S_IMG_CL[i].m_name))
			return &S_IMG_CL[i];

	return 0;
}

/** the ImageOperands bits the OpenCL environment allows on an image read or
 * write.  Offset/Lod/ConstOffset and the sampling bits are rejected by the
 * OpenCL validator; SignExtend/ZeroExtend carry no operand. */
enum S_IMG_CL_MASK_ {
	S_IMG_CL_MASK_LOD		= 0x0002,
	S_IMG_CL_MASK_SIGNEXTEND	= 0x1000,
	S_IMG_CL_MASK_ZEROEXTEND	= 0x2000
};

#define	S_IMG_CL_MASK_SUPPORTED	(	S_IMG_CL_MASK_LOD		\
					| S_IMG_CL_MASK_SIGNEXTEND	\
					| S_IMG_CL_MASK_ZEROEXTEND)

/** operand count the mask implies; the extend bits carry no operand. */
static aclspv_wrd_t s_img_cl_mask_nval(aclspv_wrd_t c_mask) {
	aclspv_wrd_t n = 0;

	if(c_mask & ~(aclspv_wrd_t)S_IMG_CL_MASK_SUPPORTED)
		return 0xFFFFFFFF;

	if(c_mask & (aclspv_wrd_t)S_IMG_CL_MASK_LOD) ++n;

	/** SignExtend / ZeroExtend carry no operand. */
	return n;
}

/** fold the ImageOperands mask. */
static aclspv_bool_t s_img_cl_word(
		const CXCursor			c_arg,
		aclspv_wrd_t* ae2f_restrict	r_word,
		h_aclspv_ctx_t			h_ctx
		) {
	const CXEvalResult	EVAL = clang_Cursor_Evaluate(c_arg);
	aclspv_wrd2_t		VAL;

	if(!EVAL) {
		err_puts("[visit::opn::img_cl] the ImageOperands mask is not a constant");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
		return 1;
	}

	if(clang_EvalResult_getKind(EVAL) != CXEval_Int) {
		err_puts("[visit::opn::img_cl] the ImageOperands mask is not an integer");
		clang_EvalResult_dispose(EVAL);
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
		return 1;
	}

	VAL = (aclspv_wrd2_t)clang_EvalResult_getAsUnsigned(EVAL);
	clang_EvalResult_dispose(EVAL);

	if(VAL > 0xFFFFFFFFu) {
		err_puts("[visit::opn::img_cl] the ImageOperands mask does not fit a word");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
		return 1;
	}

	*r_word = (aclspv_wrd_t)VAL;
	return 0;
}

/** one `aclspv_img_*` call in the OpenCL lane. */
ae2f_inline_f static aclexpr_visit_lbl_t aclexpr_visit_opn_img_cl(
		const CXCursor				c_cur,
		struct aclexpr_visit_data* ae2f_restrict	rdwr_data,
		aclexpr_visit_lbl_t			c_lbl_success,
		ae2f_unused aclexpr_visit_lbl_t		c_lbl_zero,
		aclexpr_visit_lbl_t			c_lbl_fail,
		aclexpr_visit_lbl_t			c_lbl_pass
		) {
	const struct s_img_cl* ae2f_restrict	P;
	x_scale* ae2f_restrict			NEW_SCALE;
	aclspv_wrd_t* ae2f_restrict		VEC;
	aclspv_wrd_t				N_ARG;
	aclspv_wrd_t				N_VAL;
	aclspv_wrd_t				N_OPT = 0;
	aclspv_wrd_t				MASK = 0;
	aclspv_wrd_t				i;
	CXString				SPL;

	if(c_cur.kind != CXCursor_CallExpr)
		return c_lbl_pass;

	SPL = clang_getCursorSpelling(c_cur);

	/** vendor image instructions reuse the existing img lane.  The build
	 * flag decides whether the name exists; the carve checks the context
	 * flag and the extension/capability. */
	{
		const struct s_img* V = s_img_find((const char*)SPL.data);

		if(V && s_img_is_vendor_op(V->m_op)) {
			clang_disposeString(SPL);
			return aclexpr_visit_opn_img(
					c_cur, rdwr_data
					, c_lbl_success
					, c_lbl_zero
					, c_lbl_fail
					, c_lbl_pass);
		}
	}

	P = s_img_cl_find((const char*)SPL.data);
	clang_disposeString(SPL);

	unless(P)
		return c_lbl_pass;

	N_ARG = (aclspv_wrd_t)clang_Cursor_getNumArguments(c_cur);
	N_VAL = P->m_nval;

	if(N_ARG < N_VAL) {
		err_prefix();
		err_call((void), fprintf(stderr
					, "[visit::opn::img_cl] %s takes at least %u argument(s)\n"
					, P->m_name
					, (unsigned)N_VAL));
		_aclctx_err(rdwr_data->m_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
		return c_lbl_fail;
	}

	if(P->m_mask) {
		const CXCursor MASK_ARG = clang_Cursor_getArgument(
				c_cur, (unsigned)N_VAL);

		ae2f_ifnezerr_strict(clang_Cursor_isNull(MASK_ARG)) {
			err_puts("[visit::opn::img_cl] the ImageOperands mask is missing");
			_aclctx_err(rdwr_data->m_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
			return c_lbl_fail;
		}

		if(s_img_cl_word(MASK_ARG, &MASK, rdwr_data->m_ctx))
			return c_lbl_fail;

		if(P->m_op == SpvOpImageSampleExplicitLod) {
			unless((MASK & (aclspv_wrd_t)S_IMG_CL_MASK_LOD)
					&& !(MASK & (aclspv_wrd_t)~(
						S_IMG_CL_MASK_LOD
						| S_IMG_CL_MASK_SIGNEXTEND
						| S_IMG_CL_MASK_ZEROEXTEND))) {
				err_puts("[visit::opn::img_cl] explicit sampling needs Lod and no other image operand");
				_aclctx_err(rdwr_data->m_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
				return c_lbl_fail;
			}
		} else unless(!(MASK & (aclspv_wrd_t)S_IMG_CL_MASK_LOD)) {
			err_puts("[visit::opn::img_cl] Lod is only valid on explicit sampling");
			_aclctx_err(rdwr_data->m_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
			return c_lbl_fail;
		}

		N_OPT = s_img_cl_mask_nval(MASK);

		ae2f_ifnezerr_strict(N_OPT == 0xFFFFFFFF) {
			err_prefix();
			err_call((void), fprintf(stderr
						, "[visit::opn::img_cl] unsupported ImageOperands mask 0x%x\n"
						, (unsigned)MASK));
			_aclctx_err(rdwr_data->m_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
			return c_lbl_fail;
		}

		ae2f_ifnezerr_strict(N_ARG != (aclspv_wrd_t)(N_VAL + 1u + N_OPT)) {
			err_prefix();
			err_call((void), fprintf(stderr
						, "[visit::opn::img_cl] %s takes %u argument(s)\n"
						, P->m_name
						, (unsigned)(N_VAL + 1u + N_OPT)));
			_aclctx_err(rdwr_data->m_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
			return c_lbl_fail;
		}

		N_VAL += N_OPT;
	} else {
		ae2f_ifnezerr_strict(N_ARG != N_VAL) {
			err_prefix();
			err_call((void), fprintf(stderr
						, "[visit::opn::img_cl] %s takes %u argument(s)\n"
						, P->m_name
						, (unsigned)N_VAL));
			_aclctx_err(rdwr_data->m_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
			return c_lbl_fail;
		}
	}

	NEW_SCALE = mk_scale_from_vec(
			&rdwr_data->m_ctx->m_body.m_bootscale
			, (aclspv_wrd_t)(aclutil_count_to_sz(
					ACLEXPR_OPBINCFG_END + N_VAL)
				+ (sizeof(aclexpr_opbincfg_extra)
					* ((size_t)N_VAL + 1u)))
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
	VEC[ACLEXPR_OPBINCFG_OPCODE]		= ACLEXPR_OPN_IMG_CL;

	aclmemzero(
			&VEC[ACLEXPR_OPBINCFG_END + N_VAL]
			, (aclspv_wrd_t)(sizeof(aclexpr_opbincfg_extra)
				* ((size_t)N_VAL + 1u)));

	((aclexpr_opbincfg_extra* ae2f_restrict)(void*)
	 &VEC[ACLEXPR_OPBINCFG_END + N_VAL])[N_VAL].m_literal.m_wrd = MASK;

	if(!P->m_write) {
		ae2f_ifezerr(VEC[ACLEXPR_OPBINCFG_RESTYID]
				= aclty_mk_by_cursor_default2(
					c_cur, rdwr_data->m_ctx)) {
			err_prefix();
			err_call((void), fprintf(stderr
						, "[visit::opn::img_cl] cannot type the result of %s\n"
						, P->m_name));
			_aclctx_err(rdwr_data->m_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
			return c_lbl_fail;
		}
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
		const CXCursor ARG = clang_Cursor_getArgument(c_cur, (unsigned)i);

		ae2f_ifnezerr_strict(clang_Cursor_isNull(ARG)) {
			err_puts("[visit::opn::img_cl] a fixed operand is missing");
			_aclctx_err(rdwr_data->m_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
			return c_lbl_fail;
		}

		(void)aclutil_visitfromroot(ARG, aclexpr_visit, rdwr_data);

		aclctx_err_check(rdwr_data->m_ctx)
			return c_lbl_fail;
	}

	for(i = 0; i < N_OPT; ++i) {
		const CXCursor ARG = clang_Cursor_getArgument(
				c_cur, (unsigned)(P->m_nval + 1u + i));

		ae2f_ifnezerr_strict(clang_Cursor_isNull(ARG)) {
			err_puts("[visit::opn::img_cl] an optional operand is missing");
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
