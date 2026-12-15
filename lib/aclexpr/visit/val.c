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

#include "./val.h"
#include <aclval.h>
#include <aclty/sclr.h>

#include <string.h>

struct s_sizeof_child_t {
	CXCursor	m_child;
	aclspv_bool_t	m_has;
};

static enum CXChildVisitResult s_sizeof_child(
		CXCursor			c_cur,
		ae2f_unused CXCursor		c_par,
		CXClientData			r_child
		) {
	struct s_sizeof_child_t* ae2f_restrict C = r_child;

	unless(C->m_has) {
		C->m_child = c_cur;
		C->m_has = 1;
	}

	return CXChildVisit_Break;
}

/** 1 when the cursor is the C `sizeof` type-trait expression. libclang maps
 * `UnaryExprOrTypeTraitExpr` to `CXCursor_UnaryExpr` and gives it no spelling,
 * so the kind is what identifies it. */
static aclspv_bool_t s_is_sizeof(CXCursor c_cur) {
	return (aclspv_bool_t)(c_cur.kind == CXCursor_UnaryExpr);
}

/** 1 for a type whose `sizeof` is the -1 sentinel: an opaque handle, an
 * opaque descriptor array, a cooperative matrix or a named barrier. a
 * pointer is NOT one: its C size is a pointer size, not an opaque size. */
static aclspv_bool_t s_is_opaque_size_type(
		const aclty_id_t	c_ty,
		const h_aclspv_ctx_t	h_ctx
		) {
	aclty_t* ae2f_restrict p;

	if(aclty_is_opaque_resource(c_ty, h_ctx))
		return 1;

	p = aclty_find(c_ty, h_ctx);

	unless(p)
		return 0;

	if(p->m_class == ACLTY_PTR)
		return 0;

	if(p->m_class == ACLTY_NBAR)
		return 1;

	if(p->m_class == ACLTY_EVENT)
		return 1;

	if((p->m_class == ACLTY_ARR || p->m_class == ACLTY_MAT)
			&& aclty_is_nopod(c_ty, h_ctx))
		return 1;

	return 0;
}

/** 
 * binary expression with 1 operators.
 * */
aclexpr_visit_lbl_t aclexpr_visit_op0_val(
		const CXCursor			c_cur,
		h_aclspv_ctx_t				h_ctx,
		aclexpr_opbincfg_extra*		rdwr_extra,
		aclspv_id_t* ae2f_restrict const	wr_newid,
		const aclexpr_visit_lbl_t		c_lbl_success,
		const aclexpr_visit_lbl_t		c_lbl_fail,
		const aclexpr_visit_lbl_t		c_lbl_pass
		) {
	aclexpr_literal EVRES;
	ae2fpat_assertassume(wr_newid);
	ae2fpat_assertassume(h_ctx);
	ae2fpat_assertassume(rdwr_extra);

#define		wr_type_fetched			(&(rdwr_extra)->m_type_original)
#define		rwr_literal			(&(rdwr_extra)->m_literal)
#define		r_literal_mask			(&(rdwr_extra)->m_mask_literal)

	rdwr_extra->m_mask_literal = ACLTRL_MASK_LTRL;

	switch((aclspv_cxcurkind_t)c_cur.kind) {
		/** unknown */
		default:
			return c_lbl_pass;

			/** literals */

		case CXCursor_IntegerLiteral:
		case CXCursor_FloatingLiteral:
			{
				CXEvalResult EVAL = clang_Cursor_Evaluate(c_cur);

				/** no cleanup needed. init already fucked. */
				ae2f_expected_but_else (EVAL) {
					err_puts("[visit::0::val] clang_Cursor_Evaluate failed.");
					return c_lbl_fail;
				}

				switch((aclspv_cxevalreskind_t)clang_EvalResult_getKind(EVAL)) {
					case CXEval_Int:
						dbg_puts(("Literal: intmax"));
						EVRES.m_api_intmax = clang_EvalResult_getAsLongLong(EVAL);
						clang_EvalResult_dispose(EVAL);

						dbg_prefix(i);
						dbg_call(fprintf, (stderr
									, "Value fetched: %lu\n"
									, (unsigned long)EVRES.m_api_uintmax
								  )
							);

						*wr_type_fetched = (EVRES.m_api_uintmax <= 0xFFFFFFFF 
								? ACLSPV_ID_I32 : ACLSPV_ID_I64);

						if(rwr_literal) *rwr_literal = EVRES;

						ae2fpat_assertassume_strict(*wr_type_fetched);

						ae2f_ifezerr(aclty_mk_default(
									*wr_type_fetched
									, h_ctx)) {
							return c_lbl_fail;
						}

						switch(aclty_get_sclr_width(*wr_type_fetched)) {
							case 32:
								dbg_puts("I32");
								ae2f_expected_but_else(*wr_newid = aclutil_mk_constant_val_id(
											(aclspv_wrd_t)EVRES.m_u64
											, h_ctx
											))
									return c_lbl_fail;

								return c_lbl_success;

							case 64:
								dbg_puts("I64");
								ae2f_expected_but_else(*wr_newid = aclutil_mk_constant_val64_id(
											(aclspv_wrd_t)EVRES.m_u64
											, h_ctx
											))
									return c_lbl_fail;

								return c_lbl_success;
							default:
								return c_lbl_fail;
						}

						ae2f_unreachable();

					case CXEval_Float:
						dbg_puts(("Literal: double (float casted)"));
						dbg_prefix(a);

						if(aclspv_chck_capability_from_ctx(h_ctx, SpvCapabilityFloat64)) {
							EVRES.m_dbl = clang_EvalResult_getAsDouble(EVAL);
							*wr_type_fetched = ACLSPV_ID_F64;
							dbg_call(fprintf, (stderr, "Literal fetched: %f\n", (double)EVRES.m_dbl));

							ae2f_ifezerr(*wr_newid = aclval_cfg_f64(
										EVRES.m_dbl
										, h_ctx
										))
								return c_lbl_fail;
						} else {
							EVRES.m_flt = (float)clang_EvalResult_getAsDouble(EVAL);
							*wr_type_fetched = ACLSPV_ID_F32;
							dbg_call(fprintf, (stderr, "Literal fetched: %f\n", (double)EVRES.m_flt));

							ae2f_ifezerr(*wr_newid = aclval_cfg_f32(
										EVRES.m_flt
										, h_ctx
										))
								return c_lbl_fail;
						}

						clang_EvalResult_dispose(EVAL);

						ae2fpat_assertassume_strict(*wr_type_fetched);

						*rwr_literal = EVRES;

						return c_lbl_success;

					default:
						return c_lbl_fail;
				}
			} assert(0); ae2f_unreachable();

		case CXCursor_CXXThisExpr:
			{
				h_aclcur_t p_reg;

				if(!h_ctx->m_this) {
					err_puts("[visit::0::val] `this` outside a method");
					return c_lbl_fail;
				}

				ae2f_ifezerr(p_reg = aclcur_get_node(h_ctx->m_this, h_ctx))
					return c_lbl_fail;

				*wr_type_fetched = p_reg->m_ty;
				rdwr_extra->m_mask_literal = 0;

				ae2f_ifezerr(*wr_newid = aclcur_load_reg(
							h_ctx->m_this, h_ctx, rwr_literal))
					return c_lbl_fail;

				return c_lbl_success;
			}

		case CXCursor_UnaryExpr:
			{
				struct s_sizeof_child_t	C;
				aclty_id_t		TY;

				unless(s_is_sizeof(c_cur))
					return c_lbl_pass;

				C.m_has = 0;
				C.m_child = clang_getNullCursor();

				(void)clang_visitChildren(c_cur, s_sizeof_child, &C);

				ae2f_ifezerr_strict(C.m_has) {
					err_puts("[visit::0::val] sizeof has no operand");
					return c_lbl_fail;
				}

				/** sizeof has no declaration of its own to read a layout
				 * from, so it starts from the default INITIAL value. the `_cfg`
				 * entry is where a later pass writes the enclosing
				 * expression's layout; the fallback still lives in
				 * `aclty_mk_by_cursor_default3`. */
				ae2f_ifezerr(TY = aclty_mk_by_cursor_default2_cfg(
							C.m_child
							, h_ctx
							, aclty_mk_by_default_default(h_ctx))) {
					err_puts("[visit::0::val] sizeof operand type is unresolved");
					return c_lbl_fail;
				}

				/** only an OPAQUE type has the -1 sentinel; every other
				 * sizeof is still unsupported and falls through to the
				 * operator reject. */
				unless(s_is_opaque_size_type(TY, h_ctx))
					return c_lbl_pass;

				ae2f_ifezerr(aclty_mk_default(ACLSPV_ID_I32, h_ctx))
					return c_lbl_fail;

				*wr_type_fetched = ACLSPV_ID_I32;
				rdwr_extra->m_mask_literal = ACLTRL_MASK_LTRL;
				rdwr_extra->m_literal.m_api_intmax = -1;

				ae2f_ifezerr(*wr_newid = aclutil_mk_constant_val_id(
							(aclspv_wrd_t)~0u, h_ctx))
					return c_lbl_fail;

				return c_lbl_success;
			}

		case CXCursor_DeclRefExpr:
			if(rdwr_extra->m_state0 & ACLEXPR_OPCFGX_STATE0_VAL_NO_NEED) {
				dbg_puts("[visit0::val value not needed]");
				/** no value fetched: not a compile-time literal either. */
				rdwr_extra->m_mask_literal = 0;
				return c_lbl_success;
			} else {
				const CXCursor DECL = clang_getCursorReferenced(c_cur);
				const aclspv_id_t REG = aclexpr_curreg_find(DECL, h_ctx);

				ae2f_expected_but_else(REG)
					return c_lbl_fail;

				{
					h_aclcur_t p_reg = aclcur_get_node(REG, h_ctx);

					ae2f_ifezerr(p_reg)	return c_lbl_fail;

					*wr_type_fetched = p_reg->m_ty;
				}

				/** loaded from memory: runtime value — unless the served
				 * id is a compile-time constant: a store of a literal
				 * tracks the OpConstant itself, so a reference to the
				 * register inherits the constant's literalness. the
				 * register's own stale label/loop state (phis, CHANGED)
				 * must not force a runtime op. */
				ae2f_ifezerr(*wr_newid = aclcur_load_reg(
							REG, h_ctx, rwr_literal))
					return c_lbl_fail;

				{
					const aclcur_t LB = aclcur_get_load(*wr_newid, h_ctx);

					if((LB.m_val_mask & ACLTRL_MASK_LTRL)
							== ACLTRL_MASK_LTRL) {
						rdwr_extra->m_mask_literal = ACLTRL_MASK_LTRL;
						if(rwr_literal)
							*rwr_literal = LB.m_val_lit;
					} else if(LB.m_val_mask & ACLTRL_CONST) {
						rdwr_extra->m_mask_literal = ACLTRL_MASK_CONST;
					} else {
						rdwr_extra->m_mask_literal = 0;
					}
				}
				return c_lbl_success;
			}
	}

	assert(0 && "no way you came here");
	ae2f_unreachable();

}

