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

#include "./util.h"
#include <ae2f/cc/tail.h>

#include <aclty.h>

/** read `c_ty` as one numeric scalar or vector.
 *
 * a builtin scalar has no type node, so it is recognised by its id; anything
 * else must be an `OpTypeVector` of one. */
aclspv_bool_t aclexpr_carve_num_info(
		aclspv_id_t			c_ty,
		h_aclspv_ctx_t			h_ctx,
		struct aclexpr_carve_num* ae2f_restrict r_info
		) {
	const aclty_t* ae2f_restrict P;

	r_info->m_width = 0;
	r_info->m_dim = 0;

	if(!c_ty)
		return 0;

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

/** cast the RHS value to `c_ty`.
 *
 * the store layer deliberately enforces exact type equality
 * (`aclcur_store_reg`), so an assignment `lhs = rhs` must materialise the
 * implicit C conversion first. this is the single place that does it for
 * the write carves.
 *
 * returns 0 on success, nonzero when the conversion is not possible. */
aclspv_bool_t aclexpr_carve_cast_to_ty(
		aclspv_id_t			c_ty,
		aclspv_id_t* ae2f_restrict	rw_val,
		aclexpr_opbincfg_extra* ae2f_restrict rw_extra,
		h_aclspv_ctx_t			h_ctx
		) {
	enum ACLEXPR_RET_	RET;

	if(rw_extra->m_type_original == c_ty)
		return 0;

	/** two POINTER types that differ only in STORAGE CLASS: spir-v types a
	 * pointer by the storage it names, and no instruction re-types one — a
	 * buffer pointer cannot be stored into a Function variable, whatever c
	 * says about pointer assignment. named here, because the arithmetic cast
	 * below would only report "not a case". */
	{
		const aclty_t* ae2f_restrict p_src
			= aclty_find(rw_extra->m_type_original, h_ctx);
		const aclty_t* ae2f_restrict p_dst = aclty_find(c_ty, h_ctx);

		if(p_src && p_dst
				&& p_src->m_class == ACLTY_PTR
				&& p_dst->m_class == ACLTY_PTR
				&& p_src->m_info.m_ptr.m_storage
					!= p_dst->m_info.m_ptr.m_storage
				&& p_src->m_info.m_ptr.m_type
					== p_dst->m_info.m_ptr.m_type) {
			err_puts("[carve] a pointer VALUE cannot change its storage class: "
					"spir-v types a pointer by the storage it names, so a "
					"buffer pointer cannot be held in a Function variable. "
					"index the buffer directly, or pass the pointer as a "
					"parameter");
			return 1;
		}
	}

	RET = aclexpr_arithmetic_cast(
			*rw_val
			, rw_extra->m_type_original
			, rw_extra->m_mask_literal
			, rw_extra->m_literal
			, rw_val
			, c_ty
			, &rw_extra->m_literal
			, h_ctx);

	switch(RET) {
		case ACLEXPR_RET_FAILURE:
		case ACLEXPR_RET_NOT_THE_CASE:
		default:
			return 1;

		case ACLEXPR_RET_SUCCESS_LITERAL:
			rw_extra->m_mask_literal = ACLTRL_MASK_LTRL;
			break;

		case ACLEXPR_RET_SUCCESS_CONSTANT:
			rw_extra->m_mask_literal = ACLTRL_MASK_CONST;
			break;

		case ACLEXPR_RET_SUCCESS:
			rw_extra->m_mask_literal = ACLTRL_RT;
			break;
	}

	rw_extra->m_type_original = c_ty;
	return 0;
}

/** cast the RHS value to the storage type of `c_reg`. */
aclspv_bool_t aclexpr_carve_cast_to_reg(
		aclcur_regid_t			c_reg,
		aclspv_id_t* ae2f_restrict	rw_val,
		aclexpr_opbincfg_extra* ae2f_restrict rw_extra,
		h_aclspv_ctx_t			h_ctx
		) {
	h_aclcur_t p;

	c_reg = aclcur_reg_resolve(c_reg, h_ctx);
	ae2f_ifezerr(c_reg)				return 1;
	ae2f_ifezerr(p = aclcur_get_node(c_reg, h_ctx))	return 1;

	ae2fcc_tail_f return aclexpr_carve_cast_to_ty(p->m_ty, rw_val, rw_extra, h_ctx);
}
