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
 * See the License for the full text, including LLVM Exceptions.
 */

#include "./compose.h"

#include <aclty.h>
#include <aclcur/opX.h>
#include <aclctx/err.h>
#include <aclexpr/carve/util.h>
#include <aclmem.h>

#include <util/log.h>

/** 1 when the two semantic type ids name the SAME emitted SPIR-V type.
 *
 * the instruction compares the emitted ids, so two C spellings that emit one
 * declaration (an OpenCL signed / unsigned pair, for instance) are one type
 * here as well. */
static aclspv_bool_t s_same_ty(
		const aclspv_id_t	c_a,
		const aclspv_id_t	c_b,
		const h_aclspv_ctx_t	h_ctx
		) {
	if(!c_a || !c_b)
		return 0;

	if(c_a == c_b)
		return 1;

	return (aclspv_bool_t)(aclty_type_id(c_a, h_ctx)
			== aclty_type_id(c_b, h_ctx));
}

/** the type-check of OpCompositeConstruct, on the SEMANTIC types the call
 * carries.
 *
 * spir-v's rule (and the validator's implementation) is per result class:
 *
 *  - vector: each constituent is the component type, or a vector OF that
 *    component type; the components add up to the result's width, and there
 *    are at least two constituents.
 *  - matrix: exactly one constituent per column, each the column vector type.
 *  - array: exactly one constituent per element, each the element type.
 *  - struct: exactly one constituent per member, each that member's type.
 *  - cooperative matrix: exactly one constituent, its component type.
 *
 * no conversion is applied: a constituent that is not already the required
 * type is a rejection, because the opcode has no implicit conversion. */
static aclspv_bool_t s_compose_check(
		const aclty_t* const ae2f_restrict		P_RES,
		const aclspv_wrd_t				c_num,
		const aclexpr_opbincfg_extra* const ae2f_restrict EXTRA,
		const h_aclspv_ctx_t				h_ctx
		) {
	aclspv_wrd_t i;

	switch(P_RES->m_class) {
		case ACLTY_VEC:
			{
				const aclspv_id_t	COMP = P_RES->m_info.m_vec.m_type;
				const aclspv_wrd_t	WIDTH = P_RES->m_info.m_vec.m_num;
				aclspv_wrd_t		SUM = 0;

				if(c_num < 2) {
					err_puts("[carve::opn::compose] a vector needs at least two constituents");
					return 0;
				}

				for(i = c_num; i --> 0; ) {
					const aclspv_id_t		TY = EXTRA[i].m_type_original;
					const aclty_t* ae2f_restrict	P = aclty_find(TY, h_ctx);

					if(s_same_ty(TY, COMP, h_ctx)) {
						++SUM;
						continue;
					}

					if(P && P->m_class == ACLTY_VEC
							&& s_same_ty(
								P->m_info.m_vec.m_type
								, COMP
								, h_ctx)) {
						SUM += P->m_info.m_vec.m_num;
						continue;
					}

					err_puts("[carve::opn::compose] a constituent is neither the component type nor a vector of it");
					return 0;
				}

				if(SUM != WIDTH) {
					err_puts("[carve::opn::compose] the constituent components do not add up to the result width");
					return 0;
				}
			}
			return 1;

		case ACLTY_MAT:
			{
				const aclspv_id_t	COMP = P_RES->m_info.m_mat.m_type;

				/** a cooperative matrix takes one component, not one
				 * column: it has no plain column list. */
				if(P_RES->m_info.m_mat.m_coop) {
					if(c_num != 1) {
						err_puts("[carve::opn::compose] a cooperative matrix takes one constituent");
						return 0;
					}

					if(!s_same_ty(
								EXTRA[0].m_type_original
								, COMP
								, h_ctx)) {
						err_puts("[carve::opn::compose] the constituent is not the cooperative matrix's component type");
						return 0;
					}

					return 1;
				}

				{
					const aclspv_wrd_t	COLS = P_RES->m_info.m_mat.m_num_cols;
					aclspv_id_t		TY_COL;

					if(c_num != COLS) {
						err_puts("[carve::opn::compose] the constituent count is not the matrix column count");
						return 0;
					}

					ae2f_ifezerr(TY_COL = aclty_mk_vec(
								COMP
								, P_RES->m_info.m_mat.m_num_rows
								, h_ctx))
						return 0;

					for(i = c_num; i --> 0; ) {
						if(!s_same_ty(
									EXTRA[i].m_type_original
									, TY_COL
									, h_ctx)) {
							err_puts("[carve::opn::compose] a constituent is not the matrix column type");
							return 0;
						}
					}
				}
			}
			return 1;

		case ACLTY_ARR:
			{
				const aclspv_id_t	ELM = P_RES->m_info.m_arr.m_type;

				if(P_RES->m_field0 & (aclty_field0_t)ACLTY_FIELD0_RUNTIME_ARRAY) {
					err_puts("[carve::opn::compose] a runtime array has no constituent count");
					return 0;
				}

				/** a specialization-constant length cannot be compared
				 * with the written constituent count here. */
				if(P_RES->m_info.m_arr.m_num.m_id) {
					err_puts("[carve::opn::compose] a spec-sized array cannot be type-checked here");
					return 0;
				}

				if((aclspv_wrdmax_t)c_num
						!= P_RES->m_info.m_arr.m_num.m_lit.m_max) {
					err_puts("[carve::opn::compose] the constituent count is not the array element count");
					return 0;
				}

				for(i = c_num; i --> 0; ) {
					if(!s_same_ty(
								EXTRA[i].m_type_original
								, ELM
								, h_ctx)) {
						err_puts("[carve::opn::compose] a constituent is not the array element type");
						return 0;
					}
				}
			}
			return 1;

		case ACLTY_STRUCT:
			{
				const aclspv_wrd_t	NUM_MBR
					= P_RES->m_info.m_struct.m_num_mbr;

				if(c_num != NUM_MBR) {
					err_puts("[carve::opn::compose] the constituent count is not the struct member count");
					return 0;
				}

				for(i = c_num; i --> 0; ) {
					aclty_t* ae2f_restrict M = aclty_get_struct_mbr(
							(aclty_t*)P_RES
							, i
							, h_ctx);

					ae2f_ifezerr(M) {
						err_puts("[carve::opn::compose] a struct member type is unresolved");
						return 0;
					}

					if(!s_same_ty(
								EXTRA[i].m_type_original
								, M->m_info.m_struct_mbr.m_id_mbr
								, h_ctx)) {
						err_puts("[carve::opn::compose] a constituent is not the corresponding member type");
						return 0;
					}
				}
			}
			return 1;

		case ACLTY_RESERVED:
		case ACLTY_FN:
		case ACLTY_FN_ARG:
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
			break;
	}

	err_puts("[carve::opn::compose] the result type is not a constructible composite");
	return 0;
}

aclspv_bool_t aclexpr_carve_opn_compose(
		struct aclexpr_visit_data	ae2fcc_arg_sarr_restrict(rdwr_data, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_prv_idval, 1),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_prv_extra, 1),
		ae2f_unused h_scale_t		h_lst_scale,
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + 1),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_lst_extra, 1),
		ae2f_unused acltrl_t		ae2fcc_arg_sarr_restrict(r_ltrl, 1)
		) {
	const h_aclspv_ctx_t			CTX = CTX(rdwr_data);
	const aclspv_id_t			TY = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID];
	const aclspv_wrd_t			N = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_NUMOPRND];
	const aclty_t* ae2f_restrict		P_RES;
	aclspv_id_t				ID;

	ae2f_ifezerr(TY) {
		err_puts("[carve::opn::compose] no result type");
		return ACLEXPR_CARVE_NO;
	}

	ae2f_ifezerr(P_RES = aclty_find(TY, CTX)) {
		err_puts("[carve::opn::compose] result type not found");
		return ACLEXPR_CARVE_NO;
	}

	unless(N && N <= (aclspv_wrd_t)__ACLSPV_MAX_OPRND) {
		err_puts("[carve::opn::compose] constituent count out of range");
		return ACLEXPR_CARVE_NO;
	}

	unless(s_compose_check(P_RES, N, rdwr_lst_extra, CTX)) {
		_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
		return ACLEXPR_CARVE_NO;
	}

	ae2f_ifezerr(ID = aclcur_cfg_opx(
				0
				, SpvOpCompositeConstruct
				, TY
				, (const aclspv_vid_t*)(const void*)
					&rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END]
				, N
				, CTX)) {
		err_puts("[carve::opn::compose] OpCompositeConstruct could not be emitted");
		return ACLEXPR_CARVE_NO;
	}

	*rdwr_prv_idval = ID;

	aclmemzero(rdwr_prv_extra, sizeof(*rdwr_prv_extra));
	rdwr_prv_extra->m_type_original = TY;
	rdwr_prv_extra->m_mask_literal = 0;

	return ACLEXPR_CARVE_OK;
}
