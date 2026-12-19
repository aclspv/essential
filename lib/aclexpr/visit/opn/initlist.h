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

/**
 * @file	initlist.h
 * @brief	aggregate value production: C initializer lists `{ a, b, c, ... }`
 *
 *	claims CXCursor_InitListExpr, counts the element expressions to shape an
 *	N-operand scale, and records the aggregate result type (vector / array /
 *	struct ... whatever aclty can model from the cursor type) into RESTYID.
 *	the carve lane resolves the class and emits either OpConstantComposite
 *	(all elements foldable) or an OpCompositeConstruct opX node (any runtime
 *	element); struct/union targets are a clean error (next lane).
 * */

#ifndef	aclexpr_visit_opn_initlist_h
#define	aclexpr_visit_opn_initlist_h

#include "../../op.h"
#include <aclctx/err.h>
#include "../api.h"

#include <aclcur/opX.h>

#include <aclutil/scale.h>
#include <aclutil/wrdemit.h>

#include <aclty.h>
#include <aclmem.h>

static enum CXChildVisitResult s_opn_initlist_cnt(
		ae2f_unused CXCursor			c_cur,
		ae2f_unused CXCursor			c_par,
		CXClientData				rdwr_data
		) {
	(void)++*(aclspv_wrd_t* ae2f_restrict)rdwr_data;
	return CXChildVisit_Continue;
}

/** 1 when every child of an init list is a plain expression, not a brace.
 *
 * `{1.0f, 2.0f, 3.0f, 4.0f}` types as `f4[4]` under a matrix — clang reports
 * the SURROUNDING aggregate there — and the other braces of the same list type
 * as `void`. the children are what the braces actually hold, so they decide:
 * values mean the list is one COLUMN. */
typedef struct {
	aclspv_wrd_t	m_n;
	aclspv_wrd_t	m_has_list;
} s_valkids_t;

static enum CXChildVisitResult s_valkids_visit(
		CXCursor			c_cur,
		ae2f_unused CXCursor		c_par,
		CXClientData			rdwr
		) {
	s_valkids_t* ae2f_restrict P = rdwr;

	++P->m_n;

	if(clang_getCursorKind(c_cur) == CXCursor_InitListExpr)
		P->m_has_list = 1;

	return CXChildVisit_Continue;
}

static aclspv_bool_t s_initlist_children_are_values(const CXCursor c_cur) {
	s_valkids_t V;

	V.m_n = 0;
	V.m_has_list = 0;

	clang_visitChildren(c_cur, s_valkids_visit, &V);

	return (aclspv_bool_t)(V.m_n && !V.m_has_list);
}

ae2f_inline_f static aclexpr_visit_lbl_t aclexpr_visit_opn_initlist(
		const CXCursor				c_cur,
		const h_aclspv_ctx_t			h_ctx, 
		x_aclspv_vec* ae2f_restrict const	h_cmdscale,
		aclexpr_visit_lbl_t			c_lbl_success,
		aclexpr_visit_lbl_t			c_lbl_fail,
		aclexpr_visit_lbl_t			c_lbl_pass
		)
{
	x_scale* ae2f_restrict		NEW_SCALE;
	aclspv_wrd_t* ae2f_restrict	VEC;
	aclspv_wrd_t			N;
	aclspv_id_t			TY_RES;
	aclspv_wrd_t			M;
	aclspv_bool_t			FROM_FALLBACK = 0;

	ae2fpat_assertunless(h_ctx) {
		return c_lbl_fail;
	}

	unless(CXCursor_InitListExpr == c_cur.kind)
		return c_lbl_pass;

	N = 0;
	clang_visitChildren(c_cur, s_opn_initlist_cnt, &N);

	unless(N)
		return c_lbl_fail;

	ae2f_ifezerr(TY_RES = aclty_mk_by_cursor_default(
				c_cur
				, clang_getCanonicalType(clang_getCursorType(c_cur))
				, h_ctx
				)) {
		/** the braces of a matrix-typed variable arrive with a VOID type:
		 * the shape lives on the DECLARATION, so the type this evaluation was
		 * asked for rides down in the BOOT scale — the first one, which
		 * aclexpr_eval laid out and the nested commands sit above. */
		const x_scale* ae2f_restrict P_BOOT
			= get_scale_from_vec(h_cmdscale, 0);

		if(P_BOOT) {
			const aclspv_wrd_t* ae2f_restrict BUF = get_buf_from_scale2(
					aclspv_wrd_t, h_cmdscale, *P_BOOT);

			if(BUF) {
				const aclexpr_opbincfg_extra* ae2f_restrict EX
					= (const aclexpr_opbincfg_extra*)(const void*)
					(&BUF[ACLEXPR_OPBINCFG_END + 1]);

				if(EX[1].m_type_original) {
					TY_RES = EX[1].m_type_original;
					FROM_FALLBACK = 1;
				}
			}
		}
	}

	/** a brace list of VALUES names one COLUMN when the aggregate type it was
	 * given is not the list's own: clang types the FIRST brace of a matrix
	 * initializer as the surrounding `f4[4]`, and the others as `void`. the
	 * values are what the braces hold, so the column is what they are. */
	if(TY_RES && s_initlist_children_are_values(c_cur)) {
		const aclty_t* ae2f_restrict P_R = aclty_find(TY_RES, h_ctx);

		if(P_R) {
			aclspv_id_t COL = 0;

			switch(P_R->m_class) {
				/** an array AROUND the braces is not what they hold: its
				 * ELEMENT is. */
				case ACLTY_ARR:
					COL = P_R->m_info.m_arr.m_type;
					break;

				case ACLTY_MAT:
					/** a list the DECLARATION typed keeps its matrix type —
				 * `m4 m = { *in, *in, *in, *in }` is four columns of one
				 * matrix. only a `void` list, whose type came from the
				 * declaration through the fallback, is a column. */
					if(FROM_FALLBACK)
						COL = aclty_mk_vec(
								P_R->m_info.m_mat.m_type
								, P_R->m_info.m_mat.m_num_rows
								, h_ctx);
					break;

				case ACLTY_RESERVED:
				case ACLTY_FN:
				case ACLTY_FN_ARG:
				case ACLTY_PTR:
				case ACLTY_UNTYPED_PTR:
				case ACLTY_STRUCT_MBR:
				case ACLTY_STRUCT:
				case ACLTY_DCR:
				case ACLTY_VEC:
				case ACLTY_NBAR:
				case ACLTY_EVENT:
				case ACLTY_ACCEL:
				case ACLTY_IMG:
				case ACLTY_IMG_CL:
				case ACLTY_SAMPLER:
				case ACLTY_SAMPLED_IMG:
				default:
					break;
			}

			if(COL)
				TY_RES = COL;
		}
	}

	ae2f_ifezerr(TY_RES) {
		err_puts("[visit::opn::initlist] failed to make the result type");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_PRM_INVAL_NIL);
		return c_lbl_fail;
	}

		/** a C90 union takes a single initializer for its first member, so the
	 * carve lane pads the rest with nulls. reserve member-count operand
	 * slots and extras for union targets so that padding stays in bounds. */
	M = N;
	{
		const aclty_t* const ae2f_restrict P = aclty_find(TY_RES, h_ctx);

		if(P && P->m_class == ACLTY_STRUCT
				&& (P->m_field0 & ACLTY_STRUCT_FIELD0_UNION)
				&& P->m_info.m_struct.m_num_mbr > N
				&& P->m_info.m_struct.m_num_mbr <= __ACLSPV_MAX_OPRND)
			M = P->m_info.m_struct.m_num_mbr;
	}

	NEW_SCALE = get_last_scale_from_vec(h_cmdscale);
	NEW_SCALE = mk_scale_from_vec(
			h_cmdscale
			, 
			(aclspv_wrd_t)(
				aclutil_count_to_sz(ACLEXPR_OPBINCFG_END + M)
				+ (sizeof(aclexpr_opbincfg_extra) * M)
				)
			);
	ae2f_expected_but_else(NEW_SCALE)
		return c_lbl_fail;

	VEC = get_buf_from_scale2(aclspv_wrd_t, h_cmdscale, *NEW_SCALE);

	ae2f_expected_but_else(VEC)
		return c_lbl_fail;

	VEC[ACLEXPR_OPBINCFG_NUMOPRND]	= N;
	VEC[ACLEXPR_OPBINCFG_OPCODE]	= ACLEXPR_OPN_INITLIST;
	VEC[ACLEXPR_OPBINCFG_RESTYID]	= TY_RES;

	aclmemzero(
			&VEC[ACLEXPR_OPBINCFG_END + M]
			, (aclspv_wrd_t)(sizeof(aclexpr_opbincfg_extra) * M)
			);

	return c_lbl_success;
}

#endif
