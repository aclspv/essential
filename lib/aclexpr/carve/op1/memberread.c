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

#include "./memberread.h"

#include <aclexpr/carve/elembase.h>

#include <aclexpr/carve/util.h>
#include <aclexpr/carve/ptr.h>

#include <aclty.h>
#include <aclval.h>
#include <aclcur/common.h>
#include <aclcur/op.h>
#include <aclcur/load.h>
#include <aclcur/reg/view.h>


aclspv_bool_t aclexpr_carve1_memberread(
		struct aclexpr_visit_data	ae2fcc_arg_sarr_restrict(rdwr_data, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_prv_idval, 1),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_prv_extra, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + 2),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_lst_extra, 2)
		) {
	const aclspv_id_t V = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + 0];
	const aclspv_wrd_t IDX = (aclspv_wrd_t)rdwr_lst_extra[1].m_literal.m_u64;
	const aclspv_id_t TY = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID];

	/** matrix through a POINTER: `p->col` over a pointer to a matrix names
	 * the matrix itself — its column member does not exist in SPIR-V — so the
	 * member read is the matrix loaded through that pointer. */
	{
		const aclspv_id_t REG = aclexpr_member_base_ptr(
				rdwr_lst_extra[1].m_cursor
				, CTX(rdwr_data));

		ae2f_ifnezerr_strict(REG) {
			aclspv_id_t TY_POI;
			aclspv_id_t PTR;
			aclspv_id_t DEREF;
			const aclty_t* ae2f_restrict P_POI;

			ae2f_ifezerr(TY_POI = aclexpr_ptr_ty(REG, CTX(rdwr_data))) {
				err_puts("[carve1::memberread] the base is not a pointer");
				return ACLEXPR_CARVE_NO;
			}

			P_POI = aclty_find(TY_POI, CTX(rdwr_data));

			if(P_POI && P_POI->m_class == ACLTY_MAT) {
				ae2f_ifezerr(PTR = aclexpr_ptrval(REG, CTX(rdwr_data))) {
					err_puts("[carve1::memberread] no pointer value for the base");
					return ACLEXPR_CARVE_NO;
				}

				ae2f_ifezerr(DEREF = aclcur_reg_deref(PTR, CTX(rdwr_data))) {
					err_puts("[carve1::memberread] no deref view for the base");
					return ACLEXPR_CARVE_NO;
				}

				ae2f_ifezerr(*rdwr_prv_idval = aclcur_load_reg(
							DEREF, CTX(rdwr_data), 0)) {
					err_puts("[carve1::memberread] OpLoad of the matrix failed");
					return ACLEXPR_CARVE_NO;
				}

				*rdwr_prv_extra = rdwr_lst_extra[1];
				rdwr_prv_extra->m_type_original = TY_POI;
				rdwr_prv_extra->m_mask_literal = 0;
				rdwr_prv_extra->m_extra.m_view.m_reg = DEREF;
				rdwr_prv_extra->m_state0
					|= (aclspv_wrd_t)ACLEXPR_OPCFGX_STATE0_LVALUE_VIEW;

				return ACLEXPR_CARVE_OK;
			}
		}
	}

	/** matrix lane: a matrix is carried by a struct whose only member is
	 * the column array, and the SPIR-V type is OpTypeMatrix — the array
	 * member does not exist there. reading member 0 is the matrix itself. */
	{
		const h_aclcur_t P_BASE = aclcur_get_node(V, CTX(rdwr_data));
		/** a base that is a CONSTANT value — a matrix built from a brace list
		 * is one — has no cursor node; its type is the one the operand
		 * recorded on the way in. */
		const aclspv_id_t TY_BASE = P_BASE
			? P_BASE->m_ty
			: rdwr_lst_extra[0].m_type_original;
		const aclty_t* const ae2f_restrict P_MAT
			= TY_BASE ? aclty_find(TY_BASE, CTX(rdwr_data)) : 0;

		if(P_MAT && P_MAT->m_class == ACLTY_MAT) {
			if(IDX) {
				err_puts("[carve1::memberread] a matrix has one member: the columns");
				return ACLEXPR_CARVE_NO;
			}

			*rdwr_prv_idval = V;
			*rdwr_prv_extra = rdwr_lst_extra[0];
			rdwr_prv_extra->m_type_original = TY_BASE;

			return ACLEXPR_CARVE_OK;
		}
	}


	/** DEREF view lane (D6/D7): when the base is a pointer (`p->b`) or a
	 * dereference (`(*p).b`), the member is an l-value of the storage the
	 * pointer names. load it through a DEREF-rooted MEMBER view rather than
	 * extracting it out of a loaded composite — and if that fails, fail
	 * rather than silently falling back: the value lane would need a struct
	 * base the pointer is not.
	 *
	 * the same view node is what the member-write carve builds, so read and
	 * write of one region name one l-value (aclcur_reg_deref /
	 * aclcur_reg_view dedup). */
	if(aclexpr_member_base_ptr(rdwr_lst_extra[1].m_cursor, CTX(rdwr_data))) {
		const aclspv_id_t VIEW = aclexpr_member_view(
				rdwr_lst_extra[1].m_cursor
				, TY
				, (aclspv_id_t)IDX
				, CTX(rdwr_data));

		ae2f_ifezerr(VIEW) {
			err_puts("[carve1::memberread] pointer-base member view could not be built");
			return ACLEXPR_CARVE_NO;
		}

		ae2f_ifezerr(*rdwr_prv_idval = aclcur_load_reg(VIEW, CTX(rdwr_data), 0)) {
			err_puts("[carve1::memberread] view load failed");
			return ACLEXPR_CARVE_NO;
		}

		*rdwr_prv_extra = rdwr_lst_extra[0];
		rdwr_prv_extra->m_type_original = TY;
		rdwr_prv_extra->m_extra.m_view.m_reg = VIEW;
		rdwr_prv_extra->m_state0 |= (aclspv_wrd_t)ACLEXPR_OPCFGX_STATE0_LVALUE_VIEW;

		return ACLEXPR_CARVE_OK;
	}

	/** a base whose VALUE is a pointer (`(p + 1)->x`, `(*q)->x`): the member
	 * is an l-value of the storage that address names, so a DEREF view over the
	 * value roots the same MEMBER view a named pointer would. */
	{
		aclspv_id_t	T__OPND = 0;
		const aclty_t* ae2f_restrict p_opnd = 0;

		/** the base's type: the value node's own when it has one (an
		 * arithmetic result carries it), else what the operand recorded. */
		{
			const h_aclcur_t p_v = aclcur_get_node(V, CTX(rdwr_data));

			T__OPND = p_v ? p_v->m_ty : rdwr_lst_extra[1].m_type_original;
		}

		p_opnd = T__OPND ? aclty_find(T__OPND, CTX(rdwr_data)) : 0;

		if(p_opnd && p_opnd->m_class == ACLTY_PTR) {
			aclspv_id_t	DEREF;
			aclspv_id_t	IDX0;
			h_aclcur_t	p_deref;
			aclspv_id_t	VIEW;

			ae2f_ifezerr(DEREF = aclcur_reg_deref(V, CTX(rdwr_data))) {
				err_puts("[carve1::memberread] no deref view for the base value");
				return ACLEXPR_CARVE_NO;
			}

			ae2f_ifezerr(IDX0 = aclutil_mk_constant_val_id(
						(aclspv_wrd_t)IDX, CTX(rdwr_data)))
				return ACLEXPR_CARVE_NO;

			ae2f_ifezerr(p_deref = aclcur_get_node(DEREF, CTX(rdwr_data)))
				return ACLEXPR_CARVE_NO;

			ae2f_ifezerr(VIEW = aclcur_reg_view(
						rdwr_lst_extra[1].m_cursor
						, DEREF
						, TY
						, IDX0
						, p_deref->m_d.m_reg.m_storage_class
						, ACLCUR_REGVIEW_STEP_MEMBER
						, CTX(rdwr_data))) {
				err_puts("[carve1::memberread] the member view over the value "
						"could not be built");
				return ACLEXPR_CARVE_NO;
			}

			ae2f_ifezerr(*rdwr_prv_idval = aclcur_load_reg(
						VIEW, CTX(rdwr_data), 0)) {
				err_puts("[carve1::memberread] view load failed");
				return ACLEXPR_CARVE_NO;
			}

			*rdwr_prv_extra = rdwr_lst_extra[0];
			rdwr_prv_extra->m_type_original = TY;
			rdwr_prv_extra->m_extra.m_view.m_reg = VIEW;
			rdwr_prv_extra->m_state0
				|= (aclspv_wrd_t)ACLEXPR_OPCFGX_STATE0_LVALUE_VIEW;

			return ACLEXPR_CARVE_OK;
		}
	}

	/** addressable-base view lane (D3/D5): when the base is a plain variable
	 * of struct/union type (`s.m`), the member is an l-value of the base's
	 * storage. build the SAME MEMBER view the member-write carve builds and
	 * load through it (aclcur_load_reg) — an OpAccessChain + OpLoad over the
	 * member rather than load-the-whole-composite + OpCompositeExtract. the
	 * view is SSA-tracked like any l-value, and a compound assignment through
	 * `s.m` stores back through exactly this node.
	 *
	 * a non-addressable base (a value-only node, a constant composite) has no
	 * storage to name, so aclexpr_member_view_reg returns 0 and it stays on
	 * the value lane below (D3). */
	{
		const aclspv_id_t VIEW = aclexpr_member_view_reg(
				rdwr_lst_extra[1].m_cursor
				, TY
				, (aclspv_id_t)IDX
				, CTX(rdwr_data));

		if(VIEW) {
			ae2f_ifezerr(*rdwr_prv_idval = aclcur_load_reg(VIEW, CTX(rdwr_data), 0)) {
				err_puts("[carve1::memberread] view load failed");
				return ACLEXPR_CARVE_NO;
			}

			*rdwr_prv_extra = rdwr_lst_extra[0];
			rdwr_prv_extra->m_type_original = TY;
			rdwr_prv_extra->m_extra.m_view.m_reg = VIEW;
			rdwr_prv_extra->m_state0
				|= (aclspv_wrd_t)ACLEXPR_OPCFGX_STATE0_LVALUE_VIEW;

			return ACLEXPR_CARVE_OK;
		}
	}

	/** array-element lane: `a[i].x` names a member of a storage location the
	 * ARRAY's register holds — the same two steps the write lane takes, an
	 * ELEMENT view then a MEMBER view, loaded through the second. */
	{
		aclexpr_opnd_t		ARR;
		aclspv_id_t		ARR_REG;
		h_aclcur_t		p_arr;
		aclspv_id_t		TY_ELM;
		aclspv_id_t		IDX_ID;
		aclspv_id_t		ELM_VIEW;
		aclspv_id_t		MBR_VIEW;

		ARR = aclexpr_opnd_first_child(
				aclexpr_expr_unwrap(rdwr_lst_extra[1].m_cursor));

		if(ARR.m_has
				&& clang_getCursorKind(aclexpr_expr_unwrap(ARR.m_c))
					== CXCursor_ArraySubscriptExpr) {
			aclexpr_opnd_t A_BASE;

			A_BASE = aclexpr_opnd_first_child(
					aclexpr_expr_unwrap(ARR.m_c));

			unless(A_BASE.m_has)
				return ACLEXPR_CARVE_NO;

			A_BASE.m_c = aclexpr_expr_unwrap(A_BASE.m_c);

			unless(clang_getCursorKind(A_BASE.m_c) == CXCursor_DeclRefExpr) {
				err_puts("[carve1::memberread] the base is an array element of "
						"something that is not a named array");
				_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED);
				return ACLEXPR_CARVE_NO;
			}

			ae2f_ifezerr(ARR_REG = aclexpr_opnd_reg(
						A_BASE.m_c, CTX(rdwr_data)))
				return ACLEXPR_CARVE_NO;

			ae2f_ifezerr(p_arr = aclcur_get_node(ARR_REG, CTX(rdwr_data)))
				return ACLEXPR_CARVE_NO;

			{
				const aclty_t* ae2f_restrict P_ARR
					= aclty_find(p_arr->m_ty, CTX(rdwr_data));

				/** `p[i].x`: the base may be a POINTER instead of an array —
				 * the subscript steps it and the member is selected on the
				 * element. `p[0]` is a no-op step, so the element is the
				 * pointee; a step by anything else is pointer arithmetic, and
				 * the view lane refuses it where the model has no step. */
				if(P_ARR && P_ARR->m_class == ACLTY_ARR)
					TY_ELM = P_ARR->m_info.m_arr.m_type;
				else if(P_ARR && P_ARR->m_class == ACLTY_PTR)
					TY_ELM = P_ARR->m_info.m_ptr.m_type;
				else {
					err_puts("[carve1::memberread] the base is neither an array nor a pointer");
					_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED);
					return ACLEXPR_CARVE_NO;
				}
			}

			ae2f_ifezerr(IDX_ID = aclexpr_elem_index_id(
						ARR.m_c, CTX(rdwr_data)))
				return ACLEXPR_CARVE_NO;

			ae2f_ifezerr(ELM_VIEW = aclcur_reg_view(
						clang_getNullCursor()
						, ARR_REG
						, TY_ELM
						, IDX_ID
						, p_arr->m_d.m_reg.m_storage_class
						, ACLCUR_REGVIEW_STEP_ELEMENT
						, CTX(rdwr_data)))
				return ACLEXPR_CARVE_NO;

			ae2f_ifezerr(MBR_VIEW = aclcur_reg_view(
						clang_getNullCursor()
						, ELM_VIEW
						, TY
						, aclutil_mk_constant_val_id(
							(aclspv_id_t)IDX, CTX(rdwr_data))
						, p_arr->m_d.m_reg.m_storage_class
						, ACLCUR_REGVIEW_STEP_MEMBER
						, CTX(rdwr_data)))
				return ACLEXPR_CARVE_NO;

			ae2f_ifezerr(*rdwr_prv_idval = aclcur_load_reg(
						MBR_VIEW, CTX(rdwr_data), 0)) {
				err_puts("[carve1::memberread] view load failed");
				return ACLEXPR_CARVE_NO;
			}

			*rdwr_prv_extra = rdwr_lst_extra[0];
			rdwr_prv_extra->m_type_original = TY;
			rdwr_prv_extra->m_extra.m_view.m_reg = MBR_VIEW;
			rdwr_prv_extra->m_state0
				|= (aclspv_wrd_t)ACLEXPR_OPCFGX_STATE0_LVALUE_VIEW;

			return ACLEXPR_CARVE_OK;
		}
	}

	/** the base must be a struct/union value with the indexed member. */
	{
		const h_aclcur_t P_BASE = aclcur_get_node(V, CTX(rdwr_data));
		aclspv_id_t TY_BASE = P_BASE ? P_BASE->m_ty : 0;

		/** a constant composite (the union/struct initializer's
		 * OpConstantComposite) has no aclcur cursor node: fall back
		 * to the operand's recorded type (set by OP0_VAL). */
		ae2f_ifezerr(TY_BASE)
			TY_BASE = rdwr_lst_extra[0].m_type_original;

		{
			const aclty_t* const ae2f_restrict P_TY
				= TY_BASE ? aclty_find(TY_BASE, CTX(rdwr_data)) : 0;

			ae2f_ifnezerr_strict(
					!P_TY || P_TY->m_class != ACLTY_STRUCT
					|| IDX >= P_TY->m_info.m_struct.m_num_mbr) {
				err_puts("[carve1::memberread] base is not a composite value with that member");
				return ACLEXPR_CARVE_NO;
			}
		}
	}

	ae2f_ifezerr(*rdwr_prv_idval = aclcur_cfg_op1i(
				0
				, SpvOpCompositeExtract
				, TY
				, V
				, IDX
				, CTX(rdwr_data)
				)) {
		err_puts("[carve1::memberread] OpCompositeExtract failed");
		return ACLEXPR_CARVE_NO;
	}

	*rdwr_prv_extra = rdwr_lst_extra[0];
	rdwr_prv_extra->m_type_original = TY;

	return ACLEXPR_CARVE_OK;
}

