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
 * @file	cast_numeric.h
 * @brief	int & float cast
 * */

#ifndef	aclexpr_visit_cast_numeric_h
#define	aclexpr_visit_cast_numeric_h

#include "../../op.h"
#include <aclctx/err.h>
#include "../api.h"

#include <aclutil/scale.h>
#include <aclutil/wrdemit.h>

#include <aclty.h>
#include <aclattr/matmgr.h>
#include <aclexpr.h>

/** the pointee type of a type, or 0 when it is not a pointer. */
static aclspv_id_t s_mat_ptr_pointee(
		const aclspv_id_t	c_ty,
		h_aclspv_ctx_t		h_ctx
		) {
	const aclty_t* ae2f_restrict P = c_ty ? aclty_find(c_ty, h_ctx) : 0;

	if(!P || P->m_class != ACLTY_PTR)
		return 0;

	return P->m_info.m_ptr.m_type;
}

typedef struct {
	CXCursor	m_opnd;
	aclspv_bool_t	m_has;
} s_cast_opnd_t;

/** the cast's operand: its first child that is not the named target type. */
static enum CXChildVisitResult s_cast_opnd(
		CXCursor			c_cur,
		ae2f_unused CXCursor		c_par,
		CXClientData			rdwr_h
		) {
	s_cast_opnd_t* ae2f_restrict H = rdwr_h;

	unless(c_cur.kind == CXCursor_TypeRef) {
		H->m_opnd = c_cur;
		H->m_has = 1;
		return CXChildVisit_Break;
	}

	return CXChildVisit_Continue;
}

/** 1 when the cast is a MATRIX POINTER re-type: both sides are pointers to the
 * same matrix type.
 *
 * the memory major order is not part of a type, so two matrices that differ
 * only in `aclspv_rowmgr` | `aclspv_colmgr` ARE the same type and their
 * pointers are one pointer type — the cast re-types nothing. that is exactly
 * why it has to be written out: an implicit conversion would silently
 * reinterpret which declaration's major order applies.
 *
 * it is accepted where the major order is a load/store operand rather than a
 * decoration — a COOPERATIVE matrix — and where both declarations already agree
 * on the order, in which case nothing is reinterpreted.
 *
 * @return 1 when accepted, 0 when this is not a matrix pointer re-type.
 * */
static aclspv_bool_t s_mat_ptr_cast(
		const CXCursor		c_cast,
		const h_aclspv_ctx_t	h_ctx
		) {
	s_cast_opnd_t		O;
	CXType			TY_DST;
	CXType			TY_SRC;
	aclspv_id_t		ID_DST;
	aclspv_id_t		ID_SRC;
	aclspv_id_t		POI;
	const aclty_t* ae2f_restrict P_POI;

	TY_DST = clang_getCursorType(c_cast);

	unless(TY_DST.kind == CXType_Pointer)
		return 0;

	O.m_opnd = clang_getNullCursor();
	O.m_has = 0;

	clang_visitChildren(c_cast, s_cast_opnd, &O);

	unless(O.m_has)
		return 0;

	TY_SRC = clang_getCursorType(O.m_opnd);

	unless(TY_SRC.kind == CXType_Pointer)
		return 0;

	ae2f_ifezerr(ID_DST = aclty_mk_by_cursor_default(c_cast, TY_DST, h_ctx))
		return 0;

	ae2f_ifezerr(ID_SRC = aclty_mk_by_cursor_default(O.m_opnd, TY_SRC, h_ctx))
		return 0;

	/** the two pointers must BE one pointer type: same storage class, same
	 * pointee. anything else is a real conversion this lane does not define. */
	unless(ID_DST == ID_SRC)
		return 0;

	ae2f_ifezerr(POI = s_mat_ptr_pointee(ID_DST, h_ctx))
		return 0;

	P_POI = aclty_find(POI, h_ctx);

	unless(P_POI && P_POI->m_class == ACLTY_MAT)
		return 0;

	/** a cooperative matrix carries its major order in the load/store
	 * operand, so the two declarations may disagree freely. */
	if(P_POI->m_info.m_mat.m_coop)
		return 1;

	/** otherwise the order is a decoration of the declaration: the two must
	 * agree, or the cast reinterprets memory. */
	return aclattr_matmgr_row(c_cast, TY_DST)
		== aclattr_matmgr_row(O.m_opnd, TY_SRC);
}

ae2f_inline_f static aclexpr_visit_lbl_t aclexpr_visit_op1_arithmetic_cast(
		const CXCursor				c_cur,
		const h_aclspv_ctx_t			h_ctx, 
		x_aclspv_vec* ae2f_restrict const	h_cmdscale,
		aclexpr_visit_lbl_t			c_lbl_success,
		aclexpr_visit_lbl_t			c_lbl_fail,
		aclexpr_visit_lbl_t			c_lbl_pass
		)
{
	x_scale* ae2f_restrict	NEW_SCALE;
	enum ACLEXPR_OP_	OPCODE;
	aclspv_wrd_t* ae2f_restrict VEC;

	ae2fpat_assertunless(h_ctx) {
		return c_lbl_fail;
	}

	switch((aclspv_cxcurkind_t)c_cur.kind) {
		default:
			return c_lbl_pass;

			/** casts */
		case CXCursor_CStyleCastExpr:
		case CXCursor_CXXStaticCastExpr:
		case CXCursor_CXXDynamicCastExpr:
		case CXCursor_CXXReinterpretCastExpr:
		case CXCursor_CXXConstCastExpr:
		case CXCursor_CXXFunctionalCastExpr:
			OPCODE = ACLEXPR_OP1_EXPLICIT_CAST;
			NEW_SCALE = get_last_scale_from_vec(h_cmdscale);
			NEW_SCALE = mk_scale_from_vec(
					h_cmdscale
					, 
					aclutil_count_to_sz(ACLEXPR_OPBINCFG_END + 1)
					+ (sizeof(aclexpr_opbincfg_extra))
					);
			ae2f_expected_but_else(NEW_SCALE)
				return c_lbl_fail;

			VEC = get_buf_from_scale2(aclspv_wrd_t, h_cmdscale, *NEW_SCALE);

			ae2f_expected_but_else(VEC)
				return c_lbl_fail;

			VEC[ACLEXPR_OPBINCFG_NUMOPRND]	= 1;				/** number of operands */
			VEC[ACLEXPR_OPBINCFG_OPCODE]	= (aclspv_wrd_t) OPCODE;

			aclmemzero(&VEC[ACLEXPR_OPBINCFG_END + 1], sizeof(aclexpr_opbincfg_extra));

			ae2f_ifezerr(VEC[ACLEXPR_OPBINCFG_RESTYID] = aclty_mk_by_cursor_default2(
						(c_cur)
						, h_ctx
						)) {
				err_puts("[s_cast_numeric] failed aclutil_mk_cxtp_by_cursor");
				_aclctx_err(h_ctx, ACLSPV_COMPILE_ARITHMETIC_CAST_TYPE_IS_UNDEFINED_NEW);
				return c_lbl_fail;
			}

			/** a pointer cast is not an arithmetic one; it is accepted only
			 * between two pointers to the SAME matrix type, which is what a
			 * layout-only difference between two cooperative matrices is. */
			if(s_mat_ptr_cast(c_cur, h_ctx))
				break;

			ae2f_ifezerr_strict(aclty_is_simd(VEC[ACLEXPR_OPBINCFG_RESTYID], h_ctx)) {
				err_prefix(a);
				err_call((void)
						, fprintf(
							stderr
							, "[s_cast_numeric::aclty_is_simd] %u\n"
							, (unsigned)VEC[ACLEXPR_OPBINCFG_RESTYID]));

				_aclctx_err(h_ctx, ACLSPV_COMPILE_ARITHMETIC_CAST_TYPE_IS_UNDEFINED_NEW);
				return c_lbl_fail;
			}
	}

	dbg_prefix();
	dbg_call((void), fprintf(stderr, "[s_cast_numeric::aclutil_mk_cxtp_by_cursor] %u\n", VEC[ACLEXPR_OPBINCFG_RESTYID]));

	return c_lbl_success;
}

#endif
