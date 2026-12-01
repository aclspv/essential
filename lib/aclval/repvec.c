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
 * @file repvec.c 
 * */

#include <aclval.h>
#include <aclctx/err.h>
#include <aclty.h>
#include <aclcur/opX.h>
#include <aclutil/wrdemit.h>
#include <acltrl.h>

#include <ae2f/pat/dbg.h>

ae2f_inline_f static aclval_cfg_vec_broadcast_t ae2f_ccconst s_mkret(const aclspv_wrd_t c_id, const aclspv_wrd_t c_mask) {
	aclval_cfg_vec_broadcast_t R;
	R.m_id = c_id;
	R.m_literal_mask = c_mask;
	return R;
}

aclval_cfg_vec_broadcast_t	aclval_cfg_vec_broadcast(
		const aclty_id_t	c_id_ty,
		const aclspv_vid_t c_val,
		const aclspv_wrd_t c_literal,
		h_aclspv_ctx_t h_ctx) {
	const u64_fast KEY = (u64_fast)(c_id_ty) | (((u64_fast)(c_val)) << (u64_fast)32);
	aclval_t* C = aclval_cfg_node(KEY, h_ctx);

	aclspv_id_t	VEC_COUNT = aclty_get_veccfg(c_id_ty, h_ctx).m_num;

	const aclspv_wrd_t	OPCODE_PURE = ae2f_bll_sel_bool_naive1(
			aclspv_wrd_t
			, c_literal & (ACLTRL_CONST | ACLTRL_LTRL)
			, SpvOpSpecConstantComposite
			, SpvOpCompositeConstruct);

	const aclspv_wrd_t	OPCODE = aclspv_opcode_to_wrd(OPCODE_PURE, VEC_COUNT + 2);


	x_aclspv_vec* ae2f_restrict const P_VEC =
			c_literal & (ACLTRL_CONST | ACLTRL_LTRL)
			? &h_ctx->m_section.m_types
			: &h_ctx->m_section.m_fnimpl;

	aclspv_wrd_t* ae2f_restrict const P_VWRD =
			c_literal & (ACLTRL_CONST | ACLTRL_LTRL)
			? &h_ctx->m_count.m_types
			: &h_ctx->m_count.m_fnimpl;

	const aclspv_wrd_t	ANCHOUR = *P_VWRD;

	dbg_puts("aclutil_mk_constant_repvec_id");

	ae2f_ifezerr(C) {
		h_ctx->m_id = ACLSPV_COMPILE_ALLOC_FAILED_VEC;
		return s_mkret(0, 0);
	}

	switch(VEC_COUNT) {
		case 0: return s_mkret(0, 0);
		case 1: return s_mkret(c_val, c_literal);
		default: break;
	}

	if(C->m_repvec)
		return s_mkret(C->m_repvec, C->m_repvec_literal_mask);

	{
		/** all operands are the same id: pre-fill the operand list. */
		aclspv_id_t os[16];
		aclspv_wrd_t i;

		ae2f_ifnezerr_strict(VEC_COUNT > 16) {
#if	__ACLSPV_CHECK_EXTRA
			err_puts("repvec: VEC_COUNT exceeds 16.");
#endif
			return s_mkret(0, 0);
		}

		for(i = 0; i < VEC_COUNT; ++i)
			os[i] = c_val;

		if(c_literal & (ACLTRL_CONST | ACLTRL_LTRL)) {
			/** all-constant path: emit directly into m_types. */
			ae2f_ifezerr(*P_VWRD = aclutil_emit_wrd(P_VEC, *P_VWRD + 2 + VEC_COUNT, 0)) {
				_aclctx_err(h_ctx, ACLSPV_COMPILE_ALLOC_FAILED_VEC);
				return s_mkret(0, 0);
			}

			ae2fpat_assertassume(aclutil_get_wrd_of_vec(P_VEC));

			aclutil_get_wrd_of_vec(P_VEC)[ANCHOUR + 0] = OPCODE;
			aclutil_get_wrd_of_vec(P_VEC)[ANCHOUR + 1] = aclty_type_id(c_id_ty, h_ctx);
			aclutil_get_wrd_of_vec(P_VEC)[ANCHOUR + 2] = C->m_repvec = h_ctx->m_id++;

			while(VEC_COUNT --> 0) {
				aclutil_get_wrd_of_vec(P_VEC)[ANCHOUR + 3 + VEC_COUNT] = c_val;
			}

			C->m_repvec_literal_mask = c_literal & ~(aclspv_wrd_t)ACLTRL_LTRL;

			if(c_literal & ACLTRL_LTRL) {
				C->m_repvec_literal_mask |= ACLTRL_CONST;
			}

			return s_mkret(
					C->m_repvec
					, C->m_repvec_literal_mask
				      );
		}

		/** runtime operands: build an opX node so aclcur_emit writes
		 *  OpCompositeConstruct into m_fnimpl in program order. */
		{
			aclspv_id_t OPC = aclcur_cfg_opx(
					h_ctx->m_id++
					, SpvOpCompositeConstruct
					, c_id_ty
					, os
					, VEC_COUNT
					, h_ctx
					);
			ae2f_ifezerr(OPC) {
				_aclctx_err(h_ctx, ACLSPV_COMPILE_ALLOC_FAILED);
				return s_mkret(0, 0);
			}
			C->m_repvec = OPC;
			C->m_repvec_literal_mask = c_literal & ~(aclspv_wrd_t)(ACLTRL_CONST | ACLTRL_LTRL);
			return s_mkret(OPC, C->m_repvec_literal_mask);
		}
	}
}
