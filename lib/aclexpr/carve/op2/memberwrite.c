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

#include "./memberwrite.h"

#include <aclattr/getkinder.h>
#include <aclexpr/carve/util.h>
#include <aclexpr/carve/ptr.h>
#include <aclexpr/util/unwrap.h>

#include <aclty.h>
#include <aclcur/common.h>
#include <aclcur/load.h>
#include <aclcur/op.h>
#include <aclexpr/curreg.h>

/** FieldDecl ordinal of m_c_target inside its record: the member index in
 * the aclty member chain (same walk the memberread visit uses). */
typedef struct {
	CXCursor	m_c_target;
	aclspv_wrd_t	m_idx;
	aclspv_bool_t	m_found;
} s_memberwrite_cnt_t;

static enum CXChildVisitResult s_memberwrite_cnt(
		CXCursor			c_cur,
		ae2f_unused CXCursor		c_par,
		CXClientData			rdwr_data
		) {
	s_memberwrite_cnt_t* ae2f_restrict h = rdwr_data;

	if(c_cur.kind != CXCursor_FieldDecl)
		return CXChildVisit_Continue;

	if(clang_equalCursors(c_cur, h->m_c_target)) {
		h->m_found = 1;
		return CXChildVisit_Break;
	}

	(void)++h->m_idx;
	return CXChildVisit_Continue;
}

	/** the first two children of a cursor, for a subscript's (array, index). */
typedef struct {
	CXCursor	m_c[2];
	aclspv_wrd_t	m_n;
} s_two_t;

static enum CXChildVisitResult s_two_visit(
		CXCursor		c_cur,
		ae2f_unused CXCursor	c_par,
		CXClientData		rdwr
		) {
	s_two_t* ae2f_restrict P = rdwr;

	if(P->m_n < 2)
		P->m_c[P->m_n] = c_cur;

	++P->m_n;

	return P->m_n >= 2 ? CXChildVisit_Break : CXChildVisit_Continue;
}

/** the VALUE ID of a subscript's index, for a write through an array element.
 *
 * a literal folds to a constant; a variable is loaded. anything else is an
 * expression this lane cannot evaluate on its own, so it is refused rather than
 * guessed. */
static aclspv_id_t s_elem_index_id(
		const CXCursor		c_sub,
		const h_aclspv_ctx_t	h_ctx
		) {
	s_two_t		TWO;
	CXCursor	IDX;
	CXEvalResult	EV;
	aclspv_id_t	REG;

	TWO.m_c[0] = clang_getNullCursor();
	TWO.m_c[1] = clang_getNullCursor();
	TWO.m_n = 0;

	clang_visitChildren(c_sub, s_two_visit, &TWO);

	unless(TWO.m_n >= 2)
		return 0;

	IDX = aclexpr_expr_unwrap(TWO.m_c[1]);

	ae2f_ifezerr(EV = clang_Cursor_Evaluate(IDX))
		return 0;

	if(clang_EvalResult_getKind(EV) == CXEval_Int) {
		const aclspv_id_t R = aclutil_mk_constant_val_id(
				(aclspv_wrd_t)clang_EvalResult_getAsInt(EV), h_ctx);

		clang_EvalResult_dispose(EV);
		return R;
	}

	clang_EvalResult_dispose(EV);

	unless(clang_getCursorKind(IDX) == CXCursor_DeclRefExpr) {
		err_puts("[carve2::memberwrite] the array index is neither a literal nor a variable\n");
		return 0;
	}

	ae2f_ifezerr(REG = aclexpr_opnd_reg(IDX, h_ctx))
		return 0;

	return aclcur_load_reg(REG, h_ctx, 0);
}

aclspv_bool_t aclexpr_carve2_memberwrite(
			struct aclexpr_visit_data	ae2fcc_arg_sarr_restrict(rdwr_data, 1),
			aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_prv_idval, 1),
			aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_prv_extra, 1),
			aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + 2),
			aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_lst_extra, 2),
			acltrl_t			ae2fcc_arg_sarr_restrict(r_ltrl, 1)
			) {
		rdwr_prv_extra->m_state0 |= (aclspv_wrd_t)ACLEXPR_OPCFGX_STATE0_NOPURE;

		{
			const CXCursor MREF = rdwr_lst_extra[0].m_cursor;
			const CXCursor FD = clang_getCursorReferenced(MREF);
			s_memberwrite_cnt_t CNT;

			CNT.m_c_target = FD;
			CNT.m_found = 0;
			CNT.m_idx = 0;

			unless(clang_getCursorKind(MREF) == CXCursor_MemberRefExpr) {
				err_puts("[carve2::memberwrite] lvalue is not a member reference\n");
				return ACLEXPR_CARVE_NO;
			}

			unless(clang_getCursorKind(FD) == CXCursor_FieldDecl) {
				err_puts("[carve2::memberwrite] member reference is not a field\n");
				return ACLEXPR_CARVE_NO;
			}

			/** member ordinal: FieldDecl children of the record, in order,
			 * matching the aclty member chain — bounded by the aclty member
			 * count. computed before the base split: both lanes need it. */
			clang_visitChildren(
					clang_getCursorSemanticParent(FD)
					, s_memberwrite_cnt
					, &CNT
					);

			unless(CNT.m_found) {
				err_puts("[carve2::memberwrite] field not found in its record\n");
				return ACLEXPR_CARVE_NO;
			}

			/** ghost view lane (D6/D7): `p->b = x` / `(*p).b = x` is a store
			 * into the storage the pointer names. build the SAME view the member
			 * read builds and store through it (aclcur_store_reg), instead of
			 * inserting into a loaded composite. this retires the former
			 * ParenExpr / nested-member base rejection. */
			{
				const aclspv_id_t TY_M
					= aclty_mk_by_cursor_default(FD, clang_getCursorType(FD), rdwr_data->m_ctx);

				ae2f_ifezerr(TY_M) {
					err_puts("[carve2::memberwrite] failed to make the member type\n");
					return ACLEXPR_CARVE_NO;
				}

				if(aclexpr_member_base_ptr(MREF, rdwr_data->m_ctx)) {
					const aclspv_id_t VIEW = aclexpr_member_view(
							MREF
							, TY_M
							, (aclspv_id_t)CNT.m_idx
							, rdwr_data->m_ctx);

					aclspv_id_t X = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + 1];

					ae2f_ifezerr(VIEW) {
						err_puts("[carve2::memberwrite] the member view could not be built\n");
						return ACLEXPR_CARVE_NO;
					}

					ae2f_ifnezerr_strict(!X) {
						err_puts("[carve2::memberwrite] rhs missing\n");
						return ACLEXPR_CARVE_NO;
					}

					ae2f_ifnezerr_strict(aclexpr_carve_cast_to_reg(
								VIEW
								, &X
								, &rdwr_lst_extra[1]
								, rdwr_data->m_ctx)) {
						err_puts("[carve2::memberwrite] rhs cast failed\n");
						return ACLEXPR_CARVE_NO;
					}

					ae2f_ifezerr(*rdwr_prv_idval = aclcur_store_reg(
								VIEW
								, X
								, rdwr_data->m_ctx
								)) {
						err_puts("[carve2::memberwrite] store through the member view failed\n");
						return ACLEXPR_CARVE_NO;
					}

					*rdwr_prv_extra = rdwr_lst_extra[1];
					rdwr_prv_extra->m_literal = *r_ltrl;

					return ACLEXPR_CARVE_OK;
				}

				/** addressable-base view lane (D3/D5): `s.m = x` for a plain
				 * struct variable base. build the SAME MEMBER view the read
				 * builds and store through it (aclcur_store_reg), instead of
				 * inserting into a loaded composite and storing the whole thing.
				 * the dedup makes read and write name one l-value; fall through
				 * to the value lane when the base is not addressable. */
				{
					const aclspv_id_t VIEW = aclexpr_member_view_reg(
							MREF
							, TY_M
							, (aclspv_id_t)CNT.m_idx
							, rdwr_data->m_ctx);

					if(VIEW) {
						aclspv_id_t X = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + 1];

						ae2f_ifnezerr_strict(!X) {
							err_puts("[carve2::memberwrite] rhs missing\n");
							return ACLEXPR_CARVE_NO;
						}

						ae2f_ifnezerr_strict(aclexpr_carve_cast_to_reg(
									VIEW
									, &X
									, &rdwr_lst_extra[1]
									, rdwr_data->m_ctx)) {
							err_puts("[carve2::memberwrite] rhs cast failed\n");
							return ACLEXPR_CARVE_NO;
						}

						ae2f_ifezerr(*rdwr_prv_idval = aclcur_store_reg(
									VIEW
									, X
									, rdwr_data->m_ctx
									)) {
							err_puts("[carve2::memberwrite] store through the member view failed\n");
							return ACLEXPR_CARVE_NO;
						}

						*rdwr_prv_extra = rdwr_lst_extra[1];
						rdwr_prv_extra->m_literal = *r_ltrl;

						return ACLEXPR_CARVE_OK;
					}
				}
			}

			/** value lane: the base must be a plain struct variable; the write is
			 * an OpCompositeInsert into its tracked value. */
			{
				CXCursor	B = clang_getNullCursor();
				struct aclattr_getkinder	K;

				K.m_cursor		= &B;
				K.m_res			= CXChildVisit_Break;
				K.m_num_wanted		= 1;
				K.m_num_grepped		= 0;

				clang_visitChildren(MREF, s_aclattr_getkinder_visit, &K);

				unless(K.m_num_grepped) {
					err_puts("[carve2::memberwrite] unsupported base expression (nested member / array member write deferred)\n");
					return ACLEXPR_CARVE_NO;
				}

				B = aclexpr_expr_unwrap(B);

				/** an ARRAY ELEMENT base (`a[i].x`): the element is a
				 * storage location the array's register names, so the member
				 * is reached with one more step — an ELEMENT view, then the
				 * MEMBER view — and stored through exactly what a plain
				 * `a[i]` write would use. */
				if(clang_getCursorKind(B) == CXCursor_ArraySubscriptExpr) {
					aclexpr_opnd_t		A_ARR;
					aclspv_id_t		ARR_REG;
					aclspv_id_t		IDX_ID;
					aclspv_id_t		TY_ELM;
					aclspv_id_t		ELM_VIEW;
					aclspv_id_t		MBR_VIEW;
					h_aclcur_t		p_arr;
					aclspv_id_t		X;

					A_ARR = aclexpr_opnd_first_child(B);
					ae2f_ifnezerr_strict(!A_ARR.m_has)  {
						err_puts("[carve2::memberwrite] the array element has no operand\n");
						return ACLEXPR_CARVE_NO;
					}

					A_ARR.m_c = aclexpr_expr_unwrap(A_ARR.m_c);

					unless(clang_getCursorKind(A_ARR.m_c) == CXCursor_DeclRefExpr) {
						err_puts("[carve2::memberwrite] the write base is an array element of something that is not a named array\n");
						return ACLEXPR_CARVE_NO;
					}

					ae2f_ifezerr(ARR_REG = aclexpr_curreg_find(
								clang_getCursorReferenced(A_ARR.m_c)
								, rdwr_data->m_ctx))
						return ACLEXPR_CARVE_NO;

					ae2f_ifezerr(p_arr = aclcur_get_node(ARR_REG, rdwr_data->m_ctx))
						return ACLEXPR_CARVE_NO;

					{
						const aclty_t* ae2f_restrict P_ARR
							= aclty_find(p_arr->m_ty, rdwr_data->m_ctx);

						unless(P_ARR && P_ARR->m_class == ACLTY_ARR) {
							err_puts("[carve2::memberwrite] the base is not an array\n");
							return ACLEXPR_CARVE_NO;
						}

						TY_ELM = P_ARR->m_info.m_arr.m_type;
					}

					ae2f_ifezerr(IDX_ID = s_elem_index_id(B, rdwr_data->m_ctx))
						return ACLEXPR_CARVE_NO;

					ae2f_ifezerr(ELM_VIEW = aclcur_reg_view(
								clang_getNullCursor()
								, ARR_REG
								, TY_ELM
								, IDX_ID
								, p_arr->m_d.m_reg.m_storage_class
								, ACLCUR_REGVIEW_STEP_ELEMENT
								, rdwr_data->m_ctx))
						return ACLEXPR_CARVE_NO;

					{
						const aclspv_id_t TY_M_VAL = aclty_mk_by_cursor_default(
								FD
								, clang_getCursorType(FD)
								, rdwr_data->m_ctx);

						ae2f_ifezerr(TY_M_VAL)
							return ACLEXPR_CARVE_NO;

						ae2f_ifezerr(MBR_VIEW = aclcur_reg_view(
									clang_getNullCursor()
									, ELM_VIEW
									, TY_M_VAL
									, aclutil_mk_constant_val_id(
										(aclspv_wrd_t)CNT.m_idx
										, rdwr_data->m_ctx)
									, p_arr->m_d.m_reg.m_storage_class
									, ACLCUR_REGVIEW_STEP_MEMBER
									, rdwr_data->m_ctx))
							return ACLEXPR_CARVE_NO;

						X = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + 1];

						ae2f_ifnezerr_strict(aclexpr_carve_cast_to_ty(
									TY_M_VAL
									, &X
									, &rdwr_lst_extra[1]
									, rdwr_data->m_ctx)) {
							err_puts("[carve2::memberwrite] rhs cast failed\n");
							return ACLEXPR_CARVE_NO;
						}

						ae2f_ifezerr(aclcur_store_reg(MBR_VIEW, X, rdwr_data->m_ctx))
							return ACLEXPR_CARVE_NO;
					}

					*rdwr_prv_idval = X;
					*rdwr_prv_extra = rdwr_lst_extra[1];
					rdwr_prv_extra->m_literal = *r_ltrl;

					return ACLEXPR_CARVE_OK;
				}

				unless(clang_getCursorKind(B) == CXCursor_DeclRefExpr) {
					err_puts("[carve2::memberwrite] unsupported base expression (nested member / array member write deferred)\n");
					return ACLEXPR_CARVE_NO;
				}

				{
					const aclspv_id_t REG = aclexpr_curreg_find(
							clang_getCursorReferenced(B)
							, rdwr_data->m_ctx
							);
					h_aclcur_t p_reg = aclcur_get_node(REG, rdwr_data->m_ctx);
					aclspv_id_t X = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + 1];
					const aclspv_id_t S_VAL = aclcur_load_reg(REG, rdwr_data->m_ctx, 0);

					unless(REG) {
						err_puts("[carve2::memberwrite] no register for the base variable\n");
						return ACLEXPR_CARVE_NO;
					}

					ae2f_ifezerr(p_reg) {
						err_puts("[carve2::memberwrite] base register missing as node\n");
						return ACLEXPR_CARVE_NO;
					}

					ae2f_ifnezerr_strict(!X || !S_VAL) {
						err_puts("[carve2::memberwrite] rhs or base value missing\n");
						return ACLEXPR_CARVE_NO;
					}

					{
						const aclspv_id_t TY_BASE = p_reg->m_ty;
						const aclty_t* const ae2f_restrict P_TY
							= aclty_find(TY_BASE, rdwr_data->m_ctx);
						aclspv_wrd_t NUM_MBR;

						unless(P_TY && P_TY->m_class == ACLTY_STRUCT) {
							err_puts("[carve2::memberwrite] base register is not a composite value\n");
							return ACLEXPR_CARVE_NO;
						}

						NUM_MBR = P_TY->m_info.m_struct.m_num_mbr;

						/** member ordinal: already computed above (CNT). */
						unless(CNT.m_found && CNT.m_idx < NUM_MBR) {
							err_puts("[carve2::memberwrite] member index out of the base composite\n");
							return ACLEXPR_CARVE_NO;
						}

						/** the inserted object must already have the member
						 * type; P_TY/TY_BASE are captured before the cast
						 * because it can allocate and move the arena. */
						{
							const aclspv_id_t TY_M_VAL = aclty_mk_by_cursor_default(
									FD
									, clang_getCursorType(FD)
									, rdwr_data->m_ctx);

							ae2f_ifezerr(TY_M_VAL) {
								err_puts("[carve2::memberwrite] failed to make the member type\n");
								return ACLEXPR_CARVE_NO;
							}

							ae2f_ifnezerr_strict(aclexpr_carve_cast_to_ty(
										TY_M_VAL
										, &X
										, &rdwr_lst_extra[1]
										, rdwr_data->m_ctx)) {
								err_puts("[carve2::memberwrite] rhs cast failed\n");
								return ACLEXPR_CARVE_NO;
							}
						}

						/** OpCompositeInsert: [op|6, ty(struct), id, obj(comp),
						 * m_idx] — OP3-class emission with the index as an
						 * immediate word. */
						{
							const aclspv_id_t NEW = aclcur_cfg_op2i(
									0
									, SpvOpCompositeInsert
									, TY_BASE
									, X
									, S_VAL
									, CNT.m_idx
									, rdwr_data->m_ctx
									);

							ae2f_ifezerr(NEW) {
								err_puts("[carve2::memberwrite] OpCompositeInsert failed\n");
								return ACLEXPR_CARVE_NO;
							}

							ae2f_ifezerr(*rdwr_prv_idval = aclcur_store_reg(
										REG
										, NEW
										, rdwr_data->m_ctx
										)) {
								err_puts("[carve2::memberwrite] store of the composite failed\n");
								return ACLEXPR_CARVE_NO;
							}
						}
					}
				}
			}
		}

		*rdwr_prv_extra = rdwr_lst_extra[1];
		rdwr_prv_extra->m_literal = *r_ltrl;

		return ACLEXPR_CARVE_OK;
	}

