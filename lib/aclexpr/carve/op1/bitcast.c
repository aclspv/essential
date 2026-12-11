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

#include "./bitcast.h"

#include <aclexpr/carve/util.h>
#include <aclexpr.h>

#include <aclty.h>
#include <aclcur/op.h>
#include <aclctx/id.h>
#include <aclctx/err.h>
#include <aclmem.h>

#include <util/log.h>

/** one numeric scalar or vector: its component width and component count.
 *
 * OpBitcast's numeric rule is stated in these two numbers, not in the C
 * spelling, so the carve reads them once and compares totals. */
struct s_num {
	aclspv_wrd_t	m_width;
	aclspv_wrd_t	m_dim;
};

static aclspv_bool_t s_num_info(
		const aclspv_id_t	c_ty,
		const h_aclspv_ctx_t	h_ctx,
		struct s_num* ae2f_restrict r_info
		) {
	const aclty_t* ae2f_restrict P;

	r_info->m_width = 0;
	r_info->m_dim = 0;

	if(!c_ty)
		return 0;

	/** a builtin scalar has no type node. */
	if(c_ty < (aclspv_id_t)ACLSPV_ID_END) {
		if(!aclty_is_sclr_num((aclty_sclr_t)c_ty))
			return 0;

		r_info->m_width = (aclspv_wrd_t)aclty_get_sclr_width(
				(aclty_sclr_t)c_ty);
		r_info->m_dim = 1;

		return (aclspv_bool_t)(r_info->m_width != 0);
	}

	ae2f_ifezerr(P = aclty_find(c_ty, h_ctx))
		return 0;

	unless(P->m_class == ACLTY_VEC)
		return 0;

	if(!aclty_is_sclr_num(P->m_info.m_vec.m_type))
		return 0;

	r_info->m_width = (aclspv_wrd_t)aclty_get_sclr_width(
			P->m_info.m_vec.m_type);
	r_info->m_dim = P->m_info.m_vec.m_num;

	return (aclspv_bool_t)(r_info->m_width && r_info->m_dim);
}

/** 1 when both are cooperative matrices OpBitcast may re-type.
 *
 * the instruction only requires the SHAPES to match, not the component type:
 * a signedness change keeps the same bits. the use and the scope are part of
 * the shape here, exactly as the validator checks them. */
static aclspv_bool_t s_coop_match(
		const aclty_t* ae2f_restrict	P_DST,
		const aclty_t* ae2f_restrict	P_SRC
		) {
	unless(P_DST && P_SRC)
		return 0;

	unless(P_DST->m_class == ACLTY_MAT
			&& P_SRC->m_class == ACLTY_MAT)
		return 0;

	unless(P_DST->m_info.m_mat.m_coop
			&& P_SRC->m_info.m_mat.m_coop)
		return 0;

	return (aclspv_bool_t)(
			P_DST->m_info.m_mat.m_num_rows
				== P_SRC->m_info.m_mat.m_num_rows
			&& P_DST->m_info.m_mat.m_num_cols
				== P_SRC->m_info.m_mat.m_num_cols
			&& P_DST->m_info.m_mat.m_coop_scope
				== P_SRC->m_info.m_mat.m_coop_scope
			&& P_DST->m_info.m_mat.m_coop_use
				== P_SRC->m_info.m_mat.m_coop_use
			&& P_DST->m_info.m_mat.m_coop_scope_spec
				== P_SRC->m_info.m_mat.m_coop_scope_spec
			&& P_DST->m_info.m_mat.m_coop_use_spec
				== P_SRC->m_info.m_mat.m_coop_use_spec);
}

aclspv_bool_t aclexpr_carve1_bitcast(
		struct aclexpr_visit_data	ae2fcc_arg_sarr_restrict(rdwr_data, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_prv_idval, 1),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_prv_extra, 1),
		ae2f_unused h_scale_t		h_lst_scale,
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + 2),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_lst_extra, 1),
		acltrl_t			ae2fcc_arg_sarr_restrict(r_ltrl, 1)
		) {
	const h_aclspv_ctx_t			CTX = CTX(rdwr_data);
	const aclspv_id_t			TY_DST = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID];
	const aclspv_id_t			TY_SRC = rdwr_lst_extra[0].m_type_original;
	const aclspv_id_t			X = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END];
	const aclty_t* ae2f_restrict		P_DST;
	const aclty_t* ae2f_restrict		P_SRC;
	struct s_num				DST;
	struct s_num				SRC;
	acltrl_t				LIT;
	aclspv_id_t				ID;
	enum ACLEXPR_RET_			R;

	ae2f_ifezerr(TY_DST) {
		err_puts("[carve1::bitcast] no result type");
		return ACLEXPR_CARVE_NO;
	}

	ae2f_ifezerr(TY_SRC) {
		err_puts("[carve1::bitcast] no operand type");
		return ACLEXPR_CARVE_NO;
	}

	ae2f_ifezerr(X) {
		err_puts("[carve1::bitcast] no operand value");
		return ACLEXPR_CARVE_NO;
	}

	P_DST = aclty_find(TY_DST, CTX);
	P_SRC = aclty_find(TY_SRC, CTX);

	/** the same EMITTED type has nothing to re-type: OpBitcast demands a
	 * DIFFERENT operand type, and a no-op keeps the source's literalness. */
	if(TY_DST == TY_SRC
			|| aclty_type_id(TY_DST, CTX)
				== aclty_type_id(TY_SRC, CTX)) {
		*rdwr_prv_idval = X;

		aclmemzero(rdwr_prv_extra, sizeof(*rdwr_prv_extra));
		rdwr_prv_extra->m_type_original = TY_DST;
		rdwr_prv_extra->m_mask_literal = rdwr_lst_extra[0].m_mask_literal;
		rdwr_prv_extra->m_literal = rdwr_lst_extra[0].m_literal;
		*r_ltrl = rdwr_prv_extra->m_literal;

		return ACLEXPR_CARVE_OK;
	}

	/** a cooperative matrix is opaque and has no component list, so it has
	 * its own shape rule and its own emission. */
	if(s_coop_match(P_DST, P_SRC)) {
		ae2f_ifezerr(ID = aclcur_cfg_op1(
					aclctx_newid(CTX)
					, SpvOpBitcast
					, TY_DST
					, X
					, CTX)) {
			err_puts("[carve1::bitcast] the cooperative matrix bitcast could not be emitted");
			return ACLEXPR_CARVE_NO;
		}

		*rdwr_prv_idval = ID;

		aclmemzero(rdwr_prv_extra, sizeof(*rdwr_prv_extra));
		rdwr_prv_extra->m_type_original = TY_DST;
		rdwr_prv_extra->m_mask_literal = 0;

		return ACLEXPR_CARVE_OK;
	}

	unless(s_num_info(TY_DST, CTX, &DST)
			&& s_num_info(TY_SRC, CTX, &SRC)) {
		err_puts("[carve1::bitcast] the types are not numeric scalars or vectors");
		_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
		return ACLEXPR_CARVE_NO;
	}

	if(DST.m_width * DST.m_dim != SRC.m_width * SRC.m_dim) {
		err_puts("[carve1::bitcast] the total bit widths do not match");
		_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
		return ACLEXPR_CARVE_NO;
	}

	/** when the component counts differ, the larger must be a whole
	 * multiple of the smaller: that is what maps each source component onto
	 * an exact run of result components. */
	if(DST.m_dim != SRC.m_dim) {
		const aclspv_wrd_t HI = DST.m_dim > SRC.m_dim ? DST.m_dim : SRC.m_dim;
		const aclspv_wrd_t LO = DST.m_dim > SRC.m_dim ? SRC.m_dim : DST.m_dim;

		if(HI % LO) {
			err_puts("[carve1::bitcast] the component counts are not an integer multiple");
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
			return ACLEXPR_CARVE_NO;
		}
	}

	aclmemzero(&LIT, sizeof(LIT));
	aclmemzero(rdwr_prv_extra, sizeof(*rdwr_prv_extra));

	R = aclexpr_bit_cast(
			X
			, TY_SRC
			, rdwr_lst_extra[0].m_mask_literal
			, rdwr_lst_extra[0].m_literal
			, &ID
			, TY_DST
			, &LIT
			, CTX);

	switch(R) {
		default:
		case ACLEXPR_RET_FAILURE:
		case ACLEXPR_RET_NOT_THE_CASE:
			err_puts("[carve1::bitcast] OpBitcast could not be emitted");
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
			return ACLEXPR_CARVE_NO;

		case ACLEXPR_RET_SUCCESS:
			rdwr_prv_extra->m_mask_literal = 0;
			break;

		case ACLEXPR_RET_SUCCESS_CONSTANT:
			rdwr_prv_extra->m_mask_literal = ACLTRL_MASK_CONST;
			break;

		case ACLEXPR_RET_SUCCESS_LITERAL:
			rdwr_prv_extra->m_mask_literal = ACLTRL_MASK_LTRL;
			break;
	}

	*rdwr_prv_idval = ID;
	rdwr_prv_extra->m_type_original = TY_DST;
	rdwr_prv_extra->m_literal = LIT;
	*r_ltrl = LIT;

	return ACLEXPR_CARVE_OK;
}
