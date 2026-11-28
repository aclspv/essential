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

/** @file expr.c */

#include <aclexpr.h>
#include <aclctx/err.h>
#include <aclexpr/op.h>
#include <aclcur/common.h>

#include <ae2f/pat/dbg.h>

#include <aclutil/scale.h>
#include <util/log.h>
#include <util/visitfromroot.h>

#include <aclutil/emitx.h>

enum ACLEXPR_RET_ aclspv_get_expr2(
		aclspv_vid_t* ae2f_restrict const	ret_id
		, aclty_id_t* ae2f_restrict const	r_type_opt
		, const CXCursor			c_cur
		, acltrl_t* ae2f_restrict		wr_literal_opt
		, h_aclspv_ctx_t				h_ctx
		) {
	aclspv_wrd_t* ae2f_restrict SCALE_BOOT;
	struct aclexpr_visit_data	DATA;
	const h_aclspv_ctx_t		CTX = h_ctx;

	ae2f_ifezerr(CTX)	return ACLEXPR_RET_FAILURE;

	DATA.m_ctx		= CTX;			/* context. must be pointer to context. */
	DATA.m_exprcount	= 0;			/* stack count. must be 0. */
	DATA.m_id_ret		= 0;			/* result value id */
	DATA.m_literal_flag	= ACLTRL_MASK_LTRL;	/* see enum UTIL_LITERAL_MASK_ */
	DATA.m_tyid_current	= 0;			/* type casted */
	DATA.m_num_cmdcounter	= 1;			/* count for operand */
	DATA.m_id_branch	= 0;			/* bool1 merge label */

	ae2f_expected_but_else(init_scale(&CTX->m_body.m_bootscale
				, aclutil_count_to_sz(ACLEXPR_OPBINCFG_END) + sizeof(aclspv_wrd_t)
				+ sizeof(aclexpr_opbincfg_extra)
				))
		return ACLEXPR_RET_FAILURE;

	SCALE_BOOT = get_buf_from_scale2(aclspv_wrd_t, &CTX->m_body.m_bootscale, *get_last_scale_from_vec(&CTX->m_body.m_bootscale));
	ae2fpat_assertassume(SCALE_BOOT);
	ae2fpat_assertassume(!get_last_scale_from_vec(&CTX->m_body.m_bootscale)->m_id);

	SCALE_BOOT[ACLEXPR_OPBINCFG_NUMOPRND]		= 1;
	SCALE_BOOT[ACLEXPR_OPBINCFG_RESTYID]		= 0;
	SCALE_BOOT[ACLEXPR_OPBINCFG_RESID]		= 0;
	SCALE_BOOT[ACLEXPR_OPBINCFG_OPCODE]		= 0;
#define INIT_EXTRA ((aclexpr_opbincfg_extra* ae2f_restrict)(void* ae2f_restrict)(&SCALE_BOOT[ACLEXPR_OPBINCFG_END + 1]))

	INIT_EXTRA->m_mask_literal		= 3;
	INIT_EXTRA->m_type_original		= 0;
	INIT_EXTRA->m_literal.m_api_uintmax	= 0;

	ae2f_ifnezerr(s_aclmem_cgrow2(
				&CTX->m_body.m_cmdcountstck
				, 1, sizeof(aclspv_wrd_t)
				, ACLSPV_COMPILE_ALLOC_FAILED_EXPR))
		return ACLEXPR_RET_FAILURE;

	((aclspv_wrd_t* ae2f_restrict)CTX->m_body.m_cmdcountstck.m_p)[0] = 0;

	dbg_prefix(a);
	dbg_call(fprintf, (stderr
				, "Initialising first constant sector %u[%p]\n"
				, SCALE_BOOT[1], (void*)(SCALE_BOOT + 1))
		);

	(void)aclutil_visitfromroot(c_cur, aclexpr_visit, &DATA);
	aclctx_err_check(CTX) return ACLEXPR_RET_FAILURE;

	if(wr_literal_opt)
		*wr_literal_opt = INIT_EXTRA->m_literal;

	if(r_type_opt)
		*r_type_opt = DATA.m_tyid_current;

	ae2fpat_assertassume_strict(ret_id);
	*ret_id = DATA.m_id_ret;

	return		DATA.m_literal_flag & ACLTRL_LTRL ? ACLEXPR_RET_SUCCESS_LITERAL
		: 	DATA.m_literal_flag & ACLTRL_CONST ? ACLEXPR_RET_SUCCESS_CONSTANT
		: 	ACLEXPR_RET_SUCCESS;

#undef	INIT_EXTRA
}

enum ACLEXPR_RET_ aclexpr_eval_btcast(
		aclspv_vid_t* ae2f_restrict const ret_id
		, const aclty_id_t c_type_req
		, const CXCursor c_cur
		, acltrl_t* ae2f_restrict	wr_literal_opt
		, h_aclspv_ctx_t h_ctx
		) 
{
	aclspv_wrd_t* ae2f_restrict SCALE_BOOT;
	struct aclexpr_visit_data	DATA;
	const h_aclspv_ctx_t		CTX = h_ctx;

	ae2f_ifezerr(h_ctx)	return ACLEXPR_RET_FAILURE;

	DATA.m_ctx		= h_ctx;			/* context. must be pointer to context. */
	DATA.m_exprcount	= 0;				/* stack count. must be 0. */
	DATA.m_id_ret		= 0;				/* result value id */
	DATA.m_literal_flag	= ACLTRL_MASK_LTRL;	/* see enum UTIL_LITERAL_MASK_ */
	DATA.m_tyid_current	= 0;				/* type casted */
	DATA.m_num_cmdcounter	= 1;				/* count for operand */
	DATA.m_id_branch	= 0;				/* bool1 merge label */

	ae2f_expected_but_else(init_scale(&CTX->m_body.m_bootscale
				, aclutil_count_to_sz(ACLEXPR_OPBINCFG_END) + sizeof(aclspv_wrd_t)
				+ sizeof(aclexpr_opbincfg_extra)
				))
		return ACLEXPR_RET_FAILURE;

	SCALE_BOOT = get_buf_from_scale2(aclspv_wrd_t, &CTX->m_body.m_bootscale, *get_last_scale_from_vec(&CTX->m_body.m_bootscale));
	ae2fpat_assertassume_strict(!!SCALE_BOOT);
	ae2fpat_assertassume_strict(!get_last_scale_from_vec(&CTX->m_body.m_bootscale)->m_id);

	aclmemzero(SCALE_BOOT, sizeof(aclspv_wrd_t) * (ACLEXPR_OPBINCFG_END + 1) + (sizeof(aclexpr_opbincfg_extra) << 1));

	SCALE_BOOT[ACLEXPR_OPBINCFG_NUMOPRND]		= 1;
#define INIT_EXTRA ((aclexpr_opbincfg_extra* ae2f_restrict)(void* ae2f_restrict)(&SCALE_BOOT[ACLEXPR_OPBINCFG_END + 1]))

	INIT_EXTRA->m_mask_literal		= 3;

	/** the requested type travels in the NEXT extra slot: a lane whose cursor
	 * types as void (a matrix-typed initializer) reads it from here. */
	INIT_EXTRA[1].m_type_original		= c_type_req;
	INIT_EXTRA[1].m_mask_literal		= 0;

#undef	INIT_EXTRA

	ae2f_ifnezerr(s_aclmem_cgrow2(
				&CTX->m_body.m_cmdcountstck
				, 1, sizeof(aclspv_wrd_t)
				, ACLSPV_COMPILE_ALLOC_FAILED_EXPR))
		return ACLEXPR_RET_FAILURE;
	((aclspv_wrd_t* ae2f_restrict)CTX->m_body.m_cmdcountstck.m_p)[0] = 0;

	dbg_prefix(a);
	dbg_call(fprintf
			, (stderr
				, "Initialising first constant sector %u[%p]\n"
				, SCALE_BOOT[1]
				, (void*)(SCALE_BOOT + 1))
		);

	(void)aclutil_visitfromroot(c_cur, aclexpr_visit, &DATA);
	aclctx_err_check(CTX) return ACLEXPR_RET_FAILURE;

	unless(c_type_req) {
		return 
			(DATA.m_literal_flag & ACLTRL_LTRL) ? ACLEXPR_RET_SUCCESS_LITERAL : 
			(DATA.m_literal_flag & ACLTRL_CONST) ? ACLEXPR_RET_SUCCESS_CONSTANT :
			ACLEXPR_RET_SUCCESS;
	}

	/** bitcast is not required when two types are exactly same */
	return	aclexpr_bit_cast(
			DATA.m_id_ret
			, DATA.m_tyid_current
			, DATA.m_id_ret
			, DATA.m_ret_literal 
			, ret_id
			, c_type_req
			, wr_literal_opt
			, CTX);
}

enum ACLEXPR_RET_ aclexpr_eval(
		aclspv_vid_t* ae2f_restrict const ret_id
		, const aclty_id_t c_type_req
		, const CXCursor c_cur
		, acltrl_t* ae2f_restrict	wr_literal_opt
		, h_aclspv_ctx_t h_ctx
		) {
	aclspv_wrd_t* ae2f_restrict SCALE_BOOT;
	struct aclexpr_visit_data	DATA;
	h_aclspv_ctx_t			CTX = h_ctx;

	DATA.m_ctx		= CTX;				/* context. must be pointer to context. */
	DATA.m_exprcount	= 0;				/* stack count. must be 0. */
	DATA.m_id_ret		= 0;				/* result value id */
	DATA.m_literal_flag	= ACLTRL_MASK_LTRL;		/* see enum UTIL_LITERAL_MASK_ */
	DATA.m_tyid_current	= 0;				/* type casted */
	DATA.m_num_cmdcounter	= 1;				/* count for operand */
	DATA.m_id_branch	= 0;				/* bool1 merge label */

	/** two extras: the operand's own, and the type this evaluation was ASKED
	 * for. the second one is how a braced initializer learns its target: the
	 * initializer's cursor reports void, so the declaration's type has to ride
	 * down with the scale. */
	ae2f_ifezerr(init_scale(&CTX->m_body.m_bootscale
				, aclutil_count_to_sz(ACLEXPR_OPBINCFG_END) + sizeof(aclspv_wrd_t)
				+ (sizeof(aclexpr_opbincfg_extra) << 1)
				))
		return ACLEXPR_RET_FAILURE;

	SCALE_BOOT = get_buf_from_scale2(aclspv_wrd_t, &CTX->m_body.m_bootscale, *get_last_scale_from_vec(&CTX->m_body.m_bootscale));
	ae2fpat_assertassume_strict(!!SCALE_BOOT);
	ae2fpat_assertassume_strict(!get_last_scale_from_vec(&CTX->m_body.m_bootscale)->m_id);

	aclmemzero(SCALE_BOOT, sizeof(aclspv_wrd_t) * (ACLEXPR_OPBINCFG_END + 1) + (sizeof(aclexpr_opbincfg_extra) << 1));

	SCALE_BOOT[ACLEXPR_OPBINCFG_NUMOPRND]		= 1;

#define INIT_EXTRA ((aclexpr_opbincfg_extra* ae2f_restrict)(void* ae2f_restrict)(&SCALE_BOOT[ACLEXPR_OPBINCFG_END + 1]))

	INIT_EXTRA->m_mask_literal		= 3;

	/** the requested type travels in the NEXT extra slot: a lane whose cursor
	 * types as void (a matrix-typed initializer) reads it from here. */
	INIT_EXTRA[1].m_type_original		= c_type_req;
	INIT_EXTRA[1].m_mask_literal		= 0;

#undef	INIT_EXTRA

	ae2f_ifnezerr(s_aclmem_cgrow2(
				&CTX->m_body.m_cmdcountstck
				, 1, sizeof(aclspv_wrd_t)
				, ACLSPV_COMPILE_ALLOC_FAILED_EXPR))
		return ACLEXPR_RET_FAILURE;

	((aclspv_wrd_t* ae2f_restrict)CTX->m_body.m_cmdcountstck.m_p)[0] = 0;

	dbg_prefix(a);
	dbg_call(fprintf
			, (stderr
				, "Initialising first constant sector %u[%p]\n"
				, SCALE_BOOT[1]
				, (void*)(SCALE_BOOT + 1))
		);

	(void)aclutil_visitfromroot(c_cur, aclexpr_visit, &DATA);
	aclctx_err_check(CTX) return ACLEXPR_RET_FAILURE;

	unless(c_type_req) {
		/** no cast was asked for, but the caller still owns the value:
		 * report the id the expression carved instead of leaving it
		 * untouched. a statement expression's value is collected this way. */
		*ret_id = DATA.m_id_ret;

		return 
			(DATA.m_literal_flag & ACLTRL_LTRL) ? ACLEXPR_RET_SUCCESS_LITERAL : 
			(DATA.m_literal_flag & ACLTRL_CONST) ? ACLEXPR_RET_SUCCESS_CONSTANT :
			ACLEXPR_RET_SUCCESS;
	}

	return	aclexpr_arithmetic_cast(
			DATA.m_id_ret
			, DATA.m_tyid_current 
			, DATA.m_literal_flag 
			, DATA.m_ret_literal
			, ret_id
			, c_type_req
			, wr_literal_opt
			, CTX);
}
