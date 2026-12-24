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

#include "./initlist.h"
#include <aclctx/err.h>

#include <aclexpr/carve/util.h>
#include <aclexpr/op.h>

#include <aclty.h>
#include <aclcur/common.h>
#include <aclcur/load/get.h>

#include <aclutil/wrdemit.h>

#include <ae2f/cc/switchctl.h>
#include <ae2f/pat/dbg.h>
#include <aclutil/emitx.h>

/** one 3-word OpConstantNull in the types section; valid for every member
 * type, so union padding needs no per-type zero construction. */
static aclspv_id_t s_mk_null(
		aclspv_id_t		c_ty,
		h_aclspv_ctx_t		h_ctx) {
	const aclspv_wrd_t ANCHOUR = h_ctx->m_count.m_types;
	const aclspv_id_t ID = h_ctx->m_id_rsvd++;

	ae2f_ifezerr(h_ctx->m_count.m_types = aclutil_emit_wrd(
				&h_ctx->m_section.m_types
				, ANCHOUR + 2
				, 0))
		return 0;

	aclutil_get_wrd_of_vec(&h_ctx->m_section.m_types)[ANCHOUR + 0]
		= aclspv_opcode_to_wrd(SpvOpConstantNull, 2);
	aclutil_get_wrd_of_vec(&h_ctx->m_section.m_types)[ANCHOUR + 1]
		= c_ty;
	aclutil_get_wrd_of_vec(&h_ctx->m_section.m_types)[ANCHOUR + 2]
		= ID;

	return ID;
}

aclspv_bool_t aclexpr_carve_opn_initlist(
		struct aclexpr_visit_data* const ae2f_restrict	rdwr_data,
		aclspv_wrd_t* const ae2f_restrict rdwr_prv_idval,
		aclexpr_opbincfg_extra* const ae2f_restrict rdwr_prv_extra,
		ae2f_unused h_scale_t			h_lst_scale,
		aclspv_wrd_t* const ae2f_restrict	rdwr_lst_scale_buf,
		aclexpr_opbincfg_extra* ae2f_restrict rdwr_lst_extra,
		acltrl_t* ae2f_restrict		r_ltrl
		) {
	const aclspv_wrd_t	N0	= rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_NUMOPRND];
	aclspv_wrd_t		N	= N0;
	const aclspv_id_t	TY_RES	= rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID];
	const aclty_t* ae2f_restrict P_TY;
	aclspv_id_t		TY_ELM	= 0;
	aclspv_wrd_t		EXPECTED = 0;
	aclspv_wrd_t		MASK = ACLTRL_MASK_LTRL;
	aclspv_wrd_t		i;
	/** local operand list: union pads append ids past the visited
	 * operands, but the scale's operand slots and extras share one
	 * buffer (extras = buf + END + NUMOPRND), so anything appended past
	 * the visited count would clobber extras[0]. keep pads here. */
	aclspv_id_t		OP[__ACLSPV_MAX_OPRND];
	aclexpr_opbincfg_extra* ae2f_restrict XTRA = rdwr_lst_extra;

	/** opX holds at most ACLCUR_OPX_OPRND_CAP operands; empty lists carry no value here. */
	ae2f_ifnezerr_strict(N == 0 || N > __ACLSPV_MAX_OPRND) {
		err_puts("[carve::opn::initlist] element count out of range");
		return ACLEXPR_CARVE_NO;
	}

	ae2f_ifezerr(TY_RES) {
		err_puts("[carve::opn::initlist] no result type");
		return ACLEXPR_CARVE_NO;
	}

	P_TY = aclty_find(TY_RES, CTX(rdwr_data));

	ae2f_ifezerr(P_TY) {
		err_puts("[carve::opn::initlist] result type not found");
		return ACLEXPR_CARVE_NO;
	}

	switch(P_TY->m_class) {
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
			err_prefix();
			err_call((void), fprintf(stderr
						, "[carve::opn::initlist] unsupported aggregate class (%u)\n"
						, (unsigned)P_TY->m_class));
			_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED);
			return ACLEXPR_CARVE_NO;

		case ACLTY_STRUCT:
			{
				/** struct OR union (unions also model as ACLTY_STRUCT):
				 * members are individually typed, so EXPECTED is the
				 * member count and the cast loop below resolves each
				 * operand's target type per member index. */
				EXPECTED = P_TY->m_info.m_struct.m_num_mbr;

				/** union: C90 takes a single initializer for the first
				 * member. pad the remaining members with null constants
				 * so the composite machinery below runs unchanged. the
				 * visit lane has already sized the scale for EXPECTED
				 * operand slots and extras.
				 *
				 * XTRA stays at rdwr_lst_extra (buf + END + NUMOPRND),
				 * which is where every child visit wrote its extra —
				 * for a single-element union that is the element's own
				 * slot. pad extras go to XTRA[i] (i >= 1), which the
				 * visit lane zeroed for M extras. the pad ids live in
				 * the local OP list, never in the scale buffer, so
				 * extras[0] survives untouched. */
				if((P_TY->m_field0 & ACLTY_STRUCT_FIELD0_UNION)
						&& N == 1 && EXPECTED > 1) {
					ae2f_ifnezerr_strict(EXPECTED > __ACLSPV_MAX_OPRND) {
						err_puts("[carve::opn::initlist] union member count too large");
						return ACLEXPR_CARVE_NO;
					}

					for(i = 1; i < EXPECTED; ++i) {
						const aclspv_id_t TY_I
							= aclty_get_struct_mbr((aclty_t*)P_TY, i, CTX(rdwr_data))
							->m_info.m_struct_mbr.m_id_mbr;

						ae2f_ifezerr(TY_I) {
							err_puts("[carve::opn::initlist] union member type unresolved");
							return ACLEXPR_CARVE_NO;
						}

						OP[i] = s_mk_null(TY_I, CTX(rdwr_data));

						aclmemzero(&XTRA[i], sizeof(XTRA[i]));
						XTRA[i].m_type_original = TY_I;
						XTRA[i].m_mask_literal = ACLTRL_MASK_CONST;
					}

					N = EXPECTED;
				}
			}
			break;

		case ACLTY_MAT:
			{
				/** a matrix is a composite of its COLUMNS: OpCompositeConstruct
				 * takes one operand per column, and a column is the row-wide
				 * vector. */
				unless(!P_TY->m_info.m_mat.m_coop) {
					err_puts("[carve::opn::initlist] a cooperative matrix has no plain column list");
					return ACLEXPR_CARVE_NO;
				}

				ae2f_ifezerr(TY_ELM = aclty_mk_vec(
							P_TY->m_info.m_mat.m_type
							, P_TY->m_info.m_mat.m_num_rows
							, CTX(rdwr_data)))
					return ACLEXPR_CARVE_NO;

				EXPECTED = P_TY->m_info.m_mat.m_num_cols;
			}
			break;

		case ACLTY_VEC:
			{
				const struct aclutil_cxtp_veccfg_t V = aclty_get_veccfg(TY_RES, CTX(rdwr_data));
				TY_ELM		= V.m_ty_elm;
				EXPECTED	= V.m_num;
			}
			break;

		case ACLTY_ARR:
			{
				const aclcur_lit_t LB = aclcur_get_load_lit(
						P_TY->m_info.m_arr.m_num.m_id
						, CTX(rdwr_data)
						);

				TY_ELM = P_TY->m_info.m_arr.m_type;

				/** the array length must be a plain literal (not a
				 * spec-constant) to size the list. */
				ae2f_ifnezerr_strict(
						(LB.m_mask & ACLTRL_MASK_LTRL)
						!= ACLTRL_MASK_LTRL) {
					err_puts("[carve::opn::initlist] array length is not a literal");
					return ACLEXPR_CARVE_NO;
				}

				EXPECTED = (aclspv_wrd_t)LB.m_lit.m_u64;
			}
			break;
	}

	/** for non-struct aggregates TY_ELM is the single element type;
	 * structs keep it 0 and resolve per-member targets in the loop. */
	ae2f_ifnezerr_strict(P_TY->m_class != ACLTY_STRUCT) {
		ae2f_ifezerr(TY_ELM) {
			err_puts("[carve::opn::initlist] element type unresolved");
			return ACLEXPR_CARVE_NO;
		}
	}

	ae2f_ifnezerr_strict(EXPECTED != N) {
		err_prefix();
		err_call((void), fprintf(stderr
					, "[carve::opn::initlist] count mismatch: %u elements for a %u-wide aggregate\n"
					, (unsigned)N
					, (unsigned)EXPECTED));
		return ACLEXPR_CARVE_NO;
	}

	*rdwr_prv_idval = CTX(rdwr_data)->m_id_rsvd++;

	/** cast every element into the aggregate's element type, in order.
	 * for structs/unions each member is individually typed. */
	for(i = 0; i < N0; ++i)
		OP[i] = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + i];

	for(i = 0; i < N; ++i) {
		const acltrl_t OLD_LITERAL = XTRA[i].m_literal;
		const aclspv_id_t OLD_ID = OP[i];
		const aclspv_id_t TY_I = (P_TY->m_class == ACLTY_STRUCT)
			? aclty_get_struct_mbr((aclty_t*)P_TY, i, CTX(rdwr_data))->m_info.m_struct_mbr.m_id_mbr
			: TY_ELM;
		aclspv_id_t NEW_ID;

		/** EXPECTED == m_num_mbr was checked above, so i < m_num_mbr
		 * always; guard anyway — a 0 member type must never reach the
		 * cast. */
		ae2f_ifezerr(TY_I) {
			err_puts("[carve::opn::initlist] struct member type unresolved");
			return ACLEXPR_CARVE_NO;
		}

		switch(aclexpr_arithmetic_cast(
					OLD_ID
					, XTRA[i].m_type_original
					, XTRA[i].m_mask_literal
					, OLD_LITERAL
					, &NEW_ID
					, TY_I
					, &XTRA[i].m_literal
					, CTX(rdwr_data)
					)) {
			default:
			case ACLEXPR_RET_FAILURE:
			case ACLEXPR_RET_NOT_THE_CASE:
				err_prefix(a);
				err_call((void), fprintf(stderr
							, "[carve::opn::initlist] element %u cast failed\n"
							, (unsigned)i));
				return ACLEXPR_CARVE_NO;

			case ACLEXPR_RET_SUCCESS:
				MASK &= 0;
				ae2f_fallthrough;
			case ACLEXPR_RET_SUCCESS_CONSTANT:
				MASK &= 1;
				ae2f_fallthrough;
			case ACLEXPR_RET_SUCCESS_LITERAL:
				break;
		}

		OP[i] = NEW_ID;
	}

	/** a scalar braced initializer `int x = { 3 }`: the element IS the
	 * value (a 1-wide composite does not exist). */
	if(EXPECTED == 1 && aclty_get_simd_sclr(TY_RES, rdwr_data->m_ctx)) {
		rdwr_prv_extra->m_type_original = TY_RES;
		rdwr_prv_extra->m_mask_literal = MASK;
		rdwr_prv_extra->m_literal = XTRA[0].m_literal;
		*rdwr_prv_idval = OP[0];
		*r_ltrl = rdwr_prv_extra->m_literal;
		return ACLEXPR_CARVE_OK;
	}

	rdwr_prv_extra->m_type_original = TY_RES;

	if(MASK & ACLTRL_CONST) {
		/** all elements foldable: emit OpConstantComposite straight into
		 * the types section. a composite is never a scalar literal, so
		 * the mask is CONSTANT only (0x1). */
		const aclspv_wrd_t ANCHOUR = CTX(rdwr_data)->m_count.m_types;

		ae2f_ifezerr(CTX(rdwr_data)->m_count.m_types = aclutil_emit_wrd(
					&CTX(rdwr_data)->m_section.m_types
					, (aclspv_wrd_t)(ANCHOUR + 2 + N)
					, 0)) {
			err_puts("[carve::opn::initlist] emit OpConstantComposite");
			return ACLEXPR_CARVE_NO;
		}

		aclutil_get_wrd_of_vec(&CTX(rdwr_data)->m_section.m_types)[ANCHOUR + 0]
			= aclspv_opcode_to_wrd(SpvOpConstantComposite, N + 2);
		aclutil_get_wrd_of_vec(&CTX(rdwr_data)->m_section.m_types)[ANCHOUR + 1]
			= TY_RES;
		aclutil_get_wrd_of_vec(&CTX(rdwr_data)->m_section.m_types)[ANCHOUR + 2]
			= *rdwr_prv_idval;

		for(i = N; i --> 0; ) {
			aclutil_get_wrd_of_vec(&CTX(rdwr_data)->m_section.m_types)[ANCHOUR + 3 + i]
				= OP[i];
		}

		rdwr_prv_extra->m_mask_literal = ACLTRL_MASK_CONST;
		*r_ltrl = rdwr_prv_extra->m_literal;
		return ACLEXPR_CARVE_OK;
	}

	/** any runtime element: build an OpCompositeConstruct opX node so
	 * aclcur_emit writes it into m_fnimpl in program order. */
	ae2f_ifezerr(*rdwr_prv_idval = aclcur_cfg_opx(
				*rdwr_prv_idval
				, SpvOpCompositeConstruct
				, TY_RES
				, OP
				, N
				, CTX(rdwr_data)
				)) {
		err_puts("[carve::opn::initlist] aclcur_cfg_opx OpCompositeConstruct");
		return ACLEXPR_CARVE_NO;
	}

	rdwr_prv_extra->m_mask_literal = ACLTRL_MASK_RT;
	return ACLEXPR_CARVE_OK;
}
