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

#ifndef	aclexpr_carve_lvalue_h
#define	aclexpr_carve_lvalue_h

#include <aclspv.h>
#include <aclctx/err.h>

#include <aclexpr.h>
#include <aclexpr/op.h>
#include <aclexpr/curreg.h>

#include <aclcur/common.h>
#include <aclcur/op.h>
#include <aclcur/reg/view.h>
#include <aclcur/store.h>

#include <aclexpr/carve/api.h>

#include <util/log.h>
#include <ae2f/pat/dbg.h>

/** store a compound-assignment (`+=`, `&=`, `<<=`, ...) result back to the
 * l-value the operand-0 extra named.
 *
 * the l-value operand of a compound assignment is carved as an ordinary read,
 * and that read records what the store-back needs on the extra it hands up
 * (extra[0] of the operator's scale). three shapes are possible, in the same
 * order the reads set them up:
 *
 *  - a view-rooted l-value (`*p`, `p->m`, `(*p).m`, `a[i]`):
 *    ACLEXPR_OPCFGX_STATE0_LVALUE_VIEW, and m_extra.m_view.m_reg names the
 *    view register the store walks (aclcur_store_reg).
 *  - a vector element (`v[i]`): ACLEXPR_OPCFGX_STATE0_LVALUE_VEC_ELM. a
 *    vector is a value with no address, so there is nothing to store
 *    *through*: the whole vector is rebuilt (OpVectorInsertDynamic of VAL at
 *    the read's index into the read's vector value) and stored back to the
 *    register.
 *  - a plain variable: its register is re-derived from the assignment cursor,
 *    exactly as it was before the view/vector forms existed.
 *
 * @param	rdwr_lst_extra	the operator's operand-0 extra (the l-value read)
 * @param	VAL		the computed new value of the l-value
 * @param	h_ctx		the compile context
 * @param	c_tag		a caller-supplied tag for the failure log. only the
 *			logging build can report it: when ERROR is off the tag
 *			is unused, so it is marked as such rather than removed
 *			from the signature. removing it (a second signature
 *			behind a macro) left the body's err_puts(c_tag) naming a
 *			parameter that did not exist, so `-DNDEBUG -DERROR=1` did
 *			not compile at all.
 *
 * @return	non-zero when the store landed, 0 otherwise (m_err is set).
 * */
ae2f_inline_f static aclspv_bool_t aclexpr_lvalue_storeback(
		const aclexpr_opbincfg_extra* ae2f_restrict	rdwr_lst_extra,
		const aclspv_id_t			c_val,
		const h_aclspv_ctx_t			h_ctx,
#if	ERROR
		const char*				c_tag
#else
		ae2f_unused const char*			c_tag
#endif
		)
{
	/** view-rooted l-value: the read built the view naming the region, so
	 * the store goes through it, exactly like a plain variable's. */
	if(rdwr_lst_extra->m_state0
			& (aclspv_wrd_t)ACLEXPR_OPCFGX_STATE0_LVALUE_VIEW) {
		unless(aclcur_store_reg(
					rdwr_lst_extra->m_extra.m_view.m_reg
					, c_val
					, h_ctx)) {
			err_puts(c_tag);
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
			return 0;
		}

		return 1;
	}

	/** vector element: rebuild the whole vector around the new element and
	 * store that. the vector value is the one the read already resolved —
	 * NOT re-resolved here, both because the register cannot have changed in
	 * between and because resoling a view address is emit-time and
	 * non-idempotent. */
	if(rdwr_lst_extra->m_state0
			& (aclspv_wrd_t)ACLEXPR_OPCFGX_STATE0_LVALUE_VEC_ELM) {
		aclspv_id_t NEW_VEC;

		/** OpVectorInsertDynamic: result type = the vector type, operands
		 * = (vector, component value, index) — all three are value IDS, so
		 * op3, not the immediate form. */
		unless(NEW_VEC = aclcur_cfg_op3(
					0
					, SpvOpVectorInsertDynamic
					, rdwr_lst_extra->m_extra.m_vecelm.m_ty
					, rdwr_lst_extra->m_extra.m_vecelm.m_vec
					, c_val
					, rdwr_lst_extra->m_extra.m_vecelm.m_idx
					, h_ctx)) {
			err_puts(c_tag);
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
			return 0;
		}

		unless(aclcur_store_reg(
					rdwr_lst_extra->m_extra.m_vecelm.m_reg
					, NEW_VEC
					, h_ctx)) {
			err_puts(c_tag);
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
			return 0;
		}

		return 1;
	}



	/** matrix column: rebuild the whole matrix around the new column and
	 * store that. a matrix is a value with no address, so the column cannot
	 * be stored through a view — OpCompositeInsert replaces the column in
	 * the matrix value the read resolved. */
	if(rdwr_lst_extra->m_state0
			& (aclspv_wrd_t)ACLEXPR_OPCFGX_STATE0_LVALUE_MAT_COL_DYN) {
		/** a RUNTIME index: no instruction inserts at one, so the column is
		 * reached through the matrix's own storage — an access chain indexed
		 * by the runtime value is a pointer to the column, and the store goes
		 * through it, exactly as an array element's would. */
		const aclspv_id_t	REG = rdwr_lst_extra->m_extra.m_matcol.m_reg;
		const h_aclcur_t	p_reg = aclcur_get_node(REG, h_ctx);
		aclspv_id_t		COL_TY;
		aclspv_id_t		VIEW;
		const aclty_t* ae2f_restrict p_mat = p_reg
			? aclty_find(p_reg->m_ty, h_ctx) : 0;


		unless(p_reg && p_mat && p_mat->m_class == ACLTY_MAT) {
			err_puts(c_tag);
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
			return 0;
		}

		unless(COL_TY = aclty_mk_vec(
					p_mat->m_info.m_mat.m_type
					, p_mat->m_info.m_mat.m_num_rows
					, h_ctx)) {
			err_puts(c_tag);
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
			return 0;
		}

		unless(VIEW = aclcur_reg_view(
					clang_getNullCursor()
					, REG
					, COL_TY
					, rdwr_lst_extra->m_extra.m_matcol.m_idx
					, p_reg->m_d.m_reg.m_storage_class
					, ACLCUR_REGVIEW_STEP_ELEMENT
					, h_ctx)) {
			err_puts(c_tag);
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
			return 0;
		}


		unless(aclcur_store_reg(VIEW, c_val, h_ctx)) {
			err_puts(c_tag);
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
			return 0;
		}

		return 1;
	}

	if(rdwr_lst_extra->m_state0
			& (aclspv_wrd_t)ACLEXPR_OPCFGX_STATE0_LVALUE_MAT_COL) {
		aclspv_id_t NEW_MAT;

		/** OpCompositeInsert: [op|6][ty][id][object(column)][composite]
		 * [index] — two value operands plus an immediate. */
		unless(NEW_MAT = aclcur_cfg_op2i(
					0
					, SpvOpCompositeInsert
					, rdwr_lst_extra->m_extra.m_matcol.m_ty
					, c_val
					, rdwr_lst_extra->m_extra.m_matcol.m_mat
					, rdwr_lst_extra->m_extra.m_matcol.m_idx
					, h_ctx)) {
			err_puts(c_tag);
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
			return 0;
		}

		unless(aclcur_store_reg(
					rdwr_lst_extra->m_extra.m_matcol.m_reg
					, NEW_MAT
					, h_ctx)) {
			err_puts(c_tag);
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
			return 0;
		}

		return 1;
	}

	/** plain variable: the l-value cursor names the variable. */
	{

	const aclspv_id_t REG = aclexpr_curreg_find(
			clang_getCursorReferenced(rdwr_lst_extra->m_cursor)
			, h_ctx
			);

	unless(REG) {
		err_puts(c_tag);
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
		return 0;
	}

	unless(aclcur_store_reg(REG, c_val, h_ctx)) {
		err_puts(c_tag);
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
		return 0;
	}

	}

	return 1;
}

#endif
