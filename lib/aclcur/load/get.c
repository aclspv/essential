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

#include "./get.h"
#include "../vtrack.h"
#include <aclutil/emitx.h>
#include <ae2f/cc/pause.h>

/** c_load might be somewhere in the constant area (its literal fold comes
 * back through *wr_lit when it is). */
static aclcur_t s_get_const_lit(
		aclspv_vid_t c_load,
		aclcur_lit_t* ae2f_restrict wr_lit,
		h_aclspv_ctx_t h_ctx)	
{{
	aclcur_t r = {0, };
	const aclspv_wrd_t* ae2f_restrict op = aclutil_get_wrd_of_vec(&h_ctx->m_section.m_types);
	const aclspv_wrd_t* const ae2f_restrict op_end = op + h_ctx->m_count.m_types;

	r.m_flag0 |= aclcur_flag0(ACLCUR_FLAG0_VALUE);

	while(op < op_end) unless(op[2] == c_load) goto SKIP; else switch(0xFF & *op) {
		default:
SKIP:
			op += (*op >> 16u);
			ae2fcc_pause();
			break;

			ae2f_unreachable();

V2T1:
			r.m_class	= ACLCUR_LOAD;
			r.m_val		= op[2];
			r.m_ty		= op[1];
			return r;

		case SpvOpConstant:
			/** constant being double words */
			if(((*op >> 16) - 3) < 3) {
				wr_lit->m_mask	= ACLTRL_MASK_LTRL;
				wr_lit->m_lit.m_u64	= op[3];
				if(((*op >> 16) - 3) == 2) {
					wr_lit->m_lit.m_u64	|= ((aclspv_wrd2_t)op[4] << 32);
				}
			} else {
				wr_lit->m_mask = ACLTRL_CONST;
			}
			goto V2T1;

		case SpvOpConstantTrue:
			wr_lit->m_lit.m_api_uintmax = 1;
			wr_lit->m_mask = ACLTRL_MASK_LTRL;
			goto V2T1;

		case SpvOpConstantFalse:
		case SpvOpConstantNull:
			wr_lit->m_lit.m_api_uintmax = 0;
			wr_lit->m_mask = ACLTRL_MASK_LTRL;
			goto V2T1;

		case SpvOpConstantComposite:
		case SpvOpSpecConstant:
		case SpvOpSpecConstantTrue:
		case SpvOpSpecConstantFalse:
		case SpvOpSpecConstantComposite:
		case SpvOpSpecConstantOp:
			wr_lit->m_mask = ACLTRL_CONST;
			goto V2T1;
	}

	return r;
 }}

ae2f_ccpure aclcur_lit_t aclcur_get_load_lit(
		aclspv_vid_t c_load,
		h_aclspv_ctx_t h_ctx) {
	aclcur_lit_t lit = {0, };
	h_aclcur_t p_load = aclcur_get_node(c_load, h_ctx);

	if(p_load) {
		/** a node's literal fold is cached on its tracker, never on the node:
		 * the register's memo is the single home of its value state. */
		lit.m_mask = aclcur_reg_memo_mask(p_load->m_id, h_ctx);
		lit.m_lit = aclcur_reg_memo_lit(p_load->m_id, h_ctx);
		return lit;
	}

	(void)s_get_const_lit(c_load, &lit, h_ctx);
	return lit;
}

ae2f_ccpure aclcur_t aclcur_get_load(
		aclspv_vid_t c_load,
		h_aclspv_ctx_t h_ctx) {
	h_aclcur_t p_load = aclcur_get_node(c_load, h_ctx);

	if(p_load) {
#if	__ACLSPV_CHECK_EXTRA
#define	s_assume(c)	ae2f_ifezerr((c)) { aclcur_t r = {0, }; err_puts("assume failed: " #c); return r; }
#else
#define s_assume(c)	ae2f_assume((c))
#endif
		s_assume(p_load->m_val);
		s_assume(p_load->m_flag0 & aclcur_flag0(ACLCUR_FLAG0_VALUE));
		return *p_load;
	}

	{
		aclcur_lit_t lit = {0, };
		aclcur_t r = s_get_const_lit(c_load, &lit, h_ctx);

		/**
		 * raw id fallback: the id was allocated but is backed by no aclcur
		 * node nor an m_types constant -- e.g. a value emitted directly
		 * into a section (see eval's bitcast twin). emit as a raw operand.
		 * */
		unless(r.m_val)
			r.m_val = c_load;

		return r;
	}
}
