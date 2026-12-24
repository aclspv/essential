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

#ifndef	aclexpr_carve_ptr_h
#define	aclexpr_carve_ptr_h

#include <aclspv.h>
#include <aclctx/err.h>

#include <aclty.h>
#include <aclcfg/ptr.h>
#include <aclval.h>
#include <aclcur/common.h>
#include <aclcur/load.h>
#include <aclcur/reg/view.h>
#include <aclexpr/curreg.h>

#include <aclexpr/util/unwrap.h>

#include <aclctx/capability.h>
#include <acldiag/loc.h>

#include <aclattr/getkinder.h>

/** first child cursor of an expression node: the operand of `x` in `&x`,
 * the operand of `q` in `*q`. */
typedef struct {
	CXCursor	m_c;
	aclspv_bool_t	m_has;
} aclexpr_opnd_t;

/** first child cursor of an expression node.
 *
 * needed only where the visitor did NOT recurse into the operand: an
 * assignment lvalue short-circuits on STATE0_VAL_NO_NEED before the child
 * cascade, so there extra[0].m_cursor is still the operator itself.
 * */
ae2f_inline_f static aclexpr_opnd_t aclexpr_opnd_first_child(
		CXCursor	c_op
		) {
	aclexpr_opnd_t	O;
	struct aclattr_getkinder	K;

	O.m_c = clang_getNullCursor();
	O.m_has = 0;

	K.m_cursor		= &O.m_c;
	K.m_res			= CXChildVisit_Break;
	K.m_num_wanted		= 1;
	K.m_num_grepped		= 0;

	clang_visitChildren(c_op, s_aclattr_getkinder_visit, &K);

	if(K.m_num_grepped)
		O.m_has = 1;

	return O;
}

/** the register bound to an operand cursor.
 *
 * the cursor is re-derived rather than read off the collected operand,
 * because the collected operand is the operand's VALUE (a load node for a
 * memory variable) and a value carries no address — the same move the
 * member-write carve makes for its base.
 *
 * note which cursor that is: on a read the visitor recursed into the
 * operand, and visit.c overwrites extra[0].m_cursor with each cursor on the
 * way down, so extra[0] is already the operand. on an assignment lvalue it
 * short-circuited before recursing, so extra[0] is still the operator and
 * its first child must be taken first.
 *
 * @return 0 when no register is bound to that cursor.
 * */
ae2f_inline_f static aclspv_id_t aclexpr_opnd_reg(
		CXCursor	c_opnd,
		h_aclspv_ctx_t	h_ctx
		) {
	return aclexpr_curreg_find(clang_getCursorReferenced(c_opnd), h_ctx);
}

/** the storage of a register whose ADDRESS is taken must exist.
 *
 * the keep scan materialises a variable's OpVariable only when the register
 * is live (a load or an explicit store) or carries the object's
 * ACLCUR_FLAG0_BOX_ALLOCATED request.
 * taking its address is neither: without this the OpVariable is dropped and
 * the address ends up referencing an id nothing defines.
 *
 * a POINTER-typed register is the one case where that storage cannot exist:
 * the address would be a Function variable holding a pointer, and the
 * addressing model may forbid it (see aclcfg_ptr_in_var_ok). this is refused
 * loudly, because the pointer then has no address to take. the pointer
 * itself stays usable as a VALUE.
 *
 * @return 0 when the address cannot be taken (diagnostic raised).
 * */
ae2f_inline_f static aclspv_bool_t aclexpr_ptr_taken(
		aclspv_id_t	c_reg,
		h_aclspv_ctx_t	h_ctx
		) {
	const h_aclcur_t p_reg = aclcur_get_node(c_reg, h_ctx);
	const aclty_t* const ae2f_restrict p_ty
		= p_reg ? aclty_find(p_reg->m_ty, h_ctx) : 0;

	if(p_ty && p_ty->m_class == ACLTY_PTR
			&& !aclcfg_ptr_in_var_ok(
				(enum SpvStorageClass_)p_ty->m_info.m_ptr.m_storage
				, h_ctx)) {
		const char MSG[] =
			"[aclexpr] the address of a pointer was taken, but under this "
			"addressing model a Function variable cannot hold a pointer";

		if(clang_Cursor_isNull(p_reg->m_cur))
			acldiag_reject(h_ctx
					, ACLSPV_DIAG_CODE_PTR_VAR_UNSUPPORTED
					, MSG, (aclspv_wrd_t)(sizeof(MSG) - 1u));
		else
			acldiag_reject_cursor(h_ctx
					, p_reg->m_cur
					, ACLSPV_DIAG_CODE_PTR_VAR_UNSUPPORTED
					, MSG, (aclspv_wrd_t)(sizeof(MSG) - 1u));
		return 0;
	}

	aclcur_reg_box_alloc(c_reg, h_ctx);
	return 1;
}

/** the element type of an ARRAY-typed register, 0 when it is not an array.
 *
 * an array needs no decay to be subscripted: `int a[3]` is already
 * ptr(Function, [3 x int]), so `a[i]` is one OpAccessChain from that pointer.
 * */
ae2f_inline_f static aclspv_id_t aclexpr_arr_elm_ty(
		aclspv_id_t	c_reg,
		h_aclspv_ctx_t	h_ctx
		) {
	const h_aclcur_t p_reg = aclcur_get_node(c_reg, h_ctx);
	const aclty_t* const ae2f_restrict P_TY
		= p_reg ? aclty_find(p_reg->m_ty, h_ctx) : 0;

	if(!P_TY || P_TY->m_class != ACLTY_ARR)
		return 0;

	return P_TY->m_info.m_arr.m_type;
}

/** returns non-zero when c_ty is a vector type. */
ae2f_inline_f static aclspv_bool_t aclexpr_sub_elm_is_vec(
		aclspv_id_t			c_ty,
		h_aclspv_ctx_t			h_ctx
		) {
	const aclty_t* const ae2f_restrict P_TY = c_ty ? aclty_find(c_ty, h_ctx) : 0;
	return P_TY && P_TY->m_class == ACLTY_VEC;
}

/** the SUBSCRIPT lvalue shape of one base register: the LEAF element type
 * and — for the frontend's wrapped-runtime-array idiom — the intermediate
 * view's type.
 *
 * a register feeding `a[i]` is either
 * - an ARRAY (m_ty class ACLTY_ARR): the existing single-level form, whose
 *   element type is m_info.m_arr.m_type;
 * - a POINTER (m_ty class ACLTY_PTR, i.e. an entry-point interface
 *   argument): the pointee type decides —
 *   . pointee ARRAY: single level, element = the pointee's element
 *     (`local float x[N]`, Input/Output `float x[]`-params, any
 *     pointer-to-array);
 *   . pointee STRUCT whose member 0 is an ARRAY (the wrapped-runtime-array
 *     idiom `struct { T[] }`): TWO levels — a literal-0 member select over
 *     the base, then the subscript index;
 *   . anything else (a plain value, or a struct without an array member 0):
 *     single level, element = the pointee itself. indexing past member 0 of
 *     a single-element wrapped struct is a pre-existing frontend
 *     limitation, not worsened here.
 *
 * @param[out] rdwr_ty_mid the intermediate view's m_ty when the chain is
 * two-level, 0 for the single-level forms.
 *
 * the intermediate type is member 0's ARRAY type, NOT the struct: the
 * chain is base-/0const-/idx, and aclcur_regview_addr types each level's
 * OpAccessChain as aclty_mk_ptr(that level's own m_ty, storage). the
 * 0const step lands on member 0, so its pointer type must be
 * ptr<storage, member-0 array> — an OpAccessChain over a struct that is
 * typed by the struct itself does not validate.
 *
 * @return the LEAF view's m_ty, 0 when the register is neither an array
 * nor a pointer (the subscript then has nothing it can index).
 * */
ae2f_inline_f static aclspv_id_t aclexpr_sub_elm_ty(
		aclspv_id_t			c_reg,
		h_aclspv_ctx_t			h_ctx,
		aclspv_id_t* ae2f_restrict	rdwr_ty_mid
		) {
	const h_aclcur_t p_reg = aclcur_get_node(c_reg, h_ctx);

	*rdwr_ty_mid = 0;

	/** wrapped-argument back end: the register's value is member 0's
	 * address and its native view (m_id_native) carries member 0's type.
	 * that type is exactly the intermediate step a subscript chain needs —
	 * member 0, then the element — so classify on it directly. a scalar
	 * member 0 (`struct { T }`, the workgroup / struct-pointer idiom) has
	 * no array to descend, so member 0's type is the leaf. */
	if(p_reg && p_reg->m_class == ACLCUR_REG
			&& p_reg->m_d.m_reg.m_id_native) {
		h_aclcur_t p_nat = aclcur_get_node(
				p_reg->m_d.m_reg.m_id_native, h_ctx);
		const aclty_t* const ae2f_restrict P_M0
			= p_nat ? aclty_find(p_nat->m_ty, h_ctx) : 0;

		ae2f_ifezerr(p_nat)
			return 0;

		/** member 0 is a BUILTIN scalar or vector: it has no type node, so
		 * aclty_find answers null — but it IS the leaf, not a failure. this is
		 * the `struct { T }` idiom around a `T*` (a Workgroup pointer argument
		 * is one fixed element), so member 0's own type is the element and
		 * there is no array step to descend. reporting 0 here rejected every
		 * `w[i]` on such an argument. */
		if(!P_M0)
			return p_nat->m_ty;

		if(P_M0->m_class == ACLTY_ARR) {
			/** the wrapper's member 0 is the runtime/fixed array: the
			 * chain is base-/0const-/idx, whose intermediate view
			 * carries member 0's array type. */
			*rdwr_ty_mid = p_nat->m_ty;
			return P_M0->m_info.m_arr.m_type;
		}

		return p_nat->m_ty;
	}

	{

		/** otherwise classify on the register's own logical type: a plain
		 * array register yields its element, a plain pointer its pointee. */
		const aclspv_id_t TY_CLS = p_reg ? p_reg->m_ty : 0;
		const aclty_t* const ae2f_restrict P_TY
			= TY_CLS ? aclty_find(TY_CLS, h_ctx) : 0;

		if(!P_TY)
			return 0;

		switch((aclspv_wrd_t)P_TY->m_class) {
			case ACLTY_VEC:
				/** vector: one level, the element type. */
				return P_TY->m_info.m_vec.m_type;

			case ACLTY_ARR:
				return P_TY->m_info.m_arr.m_type;

			case ACLTY_PTR:
				{
					const aclspv_id_t		TY_POI
						= P_TY->m_info.m_ptr.m_type;
					const aclty_t* ae2f_restrict	P_POI
						= TY_POI >= (aclspv_id_t)ACLSPV_ID_END
							? aclty_find(TY_POI, h_ctx)
							: 0;

					/** a DEFAULT scalar (`i32`, `f32`, ...) is not a node: it
					 * has no unique entry to find, and its id IS the element a
					 * pointer to it names. */
					if(!P_POI && TY_POI < (aclspv_id_t)ACLSPV_ID_END)
						return TY_POI;

					ae2f_ifezerr(P_POI)
						return 0;

					/** pointer to an array: one level, the pointee's element. */
					if(P_POI->m_class == ACLTY_ARR)
						return P_POI->m_info.m_arr.m_type;

					/** pointer to the wrapped-runtime-array struct: two levels.
					 * member 0 only — the idiom is `struct { T[] }`; any other
					 * member layout is not an array wrapper. */
					if(P_POI->m_class == ACLTY_STRUCT) {
						const aclty_t* const ae2f_restrict P_MBR0
							= aclty_get_struct_mbr(
									(aclty_t*)P_POI
									, 0
									, h_ctx
									);
						const aclty_t* const ae2f_restrict P_MBR0_TY
							= P_MBR0 ? aclty_find(
									P_MBR0->m_info.m_struct_mbr.m_id_mbr
									, h_ctx
									) : 0;

						if(P_MBR0_TY && P_MBR0_TY->m_class == ACLTY_ARR) {
							*rdwr_ty_mid = P_MBR0->m_info.m_struct_mbr.m_id_mbr;
							return P_MBR0_TY->m_info.m_arr.m_type;
						}
					}

					/** pointer to a plain value (or a struct with no array
					 * member 0): one level, the pointee. */
					return P_TY->m_info.m_ptr.m_type;
				}

			case ACLTY_MAT:
				/** matrix: one level, the column vector type. */
				return aclty_mk_vec(
						P_TY->m_info.m_mat.m_type
						, P_TY->m_info.m_mat.m_num_rows
						, h_ctx
						);

			case ACLTY_NBAR:
			case ACLTY_EVENT:
			default:
				return 0;
		}
	}
}

/**
 * the pointer VALUE carried by a register node — the SPIR-V id holding an
 * address, as opposed to m_addr which yields the address OF the register's
 * own storage.
 *
 * - ALIAS2 view: the view *is* an address (it owns no storage), so its
 *   m_addr hook is the value: one appended OpAccessChain, a freshly minted
 *   id. EMIT-TIME, APPENDING, NON-IDEMPOTENT by contract — never cache the
 *   result and never call this twice for one use.
 * - any other register: the register's own value. aclcur_load_reg decides
 *   between emitting an OpLoad (a memory variable) and handing back the
 *   tracked value (a value / a function parameter, whose id is already the
 *   pointer in logical addressing).
 *
 * @return 0 on failure.
 * */
ae2f_inline_f static aclspv_id_t aclexpr_ptrval(
		aclspv_id_t	c_reg,
		h_aclspv_ctx_t	h_ctx
		) {
	/** D7 unified deref rule, keyed on the register kind: ALIAS2 view ->
	 * m_addr (a DEREF view's address is its pointer value); any other
	 * register -> aclcur_load_reg. */
	return aclcur_reg_ptrval(c_reg, h_ctx);
}

/** the storage class of a register whose type is a pointer; Function when
 * the register is missing or not a pointer. this is the class any view built
 * off the register's pointer value must declare its OpAccessChain with. */
ae2f_inline_f static aclspv_wrd_t aclexpr_ptr_storage(
		aclspv_id_t	c_reg,
		h_aclspv_ctx_t	h_ctx
		) {
	const h_aclcur_t p_reg = aclcur_get_node(c_reg, h_ctx);
	const aclty_t* const ae2f_restrict P_TY
		= p_reg ? aclty_find(p_reg->m_ty, h_ctx) : 0;

	if(!P_TY || P_TY->m_class != ACLTY_PTR)
		return (aclspv_wrd_t)SpvStorageClassFunction;

	return (aclspv_wrd_t)P_TY->m_info.m_ptr.m_storage;
}

/** the pointer register a member reference indexes THROUGH, when its base is
 * a bare pointer (arrow `p->m`) or a dereference (`(*p).m`); 0 otherwise.
 *
 * only the DIRECT base child is classified, so `p->b.c` stays on the value
 * path: its outer member's base child is the inner MemberRefExpr (a struct),
 * not a pointer. this is what keeps `p->b.c` from mis-rooting at `p`.
 *
 * @return the pointer register id, or 0 when the base is anything else (a
 * struct value) or the register is unavailable.
 * */
ae2f_inline_f static aclspv_id_t aclexpr_member_base_ptr(
		CXCursor		c_mref,
		h_aclspv_ctx_t		h_ctx
		) {
	aclexpr_opnd_t OB;
	CXCursor C;

	if(clang_getCursorKind(c_mref) != CXCursor_MemberRefExpr)
		return 0;

	OB = aclexpr_opnd_first_child(c_mref);

	/** libclang hides the implicit base of `x` inside a method body. the
	 * method's `this` pointer is the base in that case. */
	if(!OB.m_has) {
		return h_ctx->m_this;
	}

	C = aclexpr_expr_unwrap(OB.m_c);

	if(clang_getCursorKind(C) == CXCursor_CXXThisExpr)
		return h_ctx->m_this;

	/** `(*p).m` / `((*p)).m`: a deref base — resolve through its operand. */
	if(clang_getCursorKind(C) == CXCursor_UnaryOperator
			&& clang_getCursorUnaryOperatorKind(C) == CXUnaryOperator_Deref) {
		aclexpr_opnd_t U = aclexpr_opnd_first_child(C);

		if(!U.m_has)
			return 0;

		C = aclexpr_expr_unwrap(U.m_c);
	} else if(clang_getCursorType(C).kind != CXType_Pointer) {
		/** a struct value base: not a pointer/deref member access. */
		return 0;
	}

	return aclexpr_opnd_reg(C, h_ctx);
}

/** the (DEREF-rooted) MEMBER view of a member reference whose base is a
 * pointer/deref, or 0 when the base is not one.
 *
 * this is the single construction point shared by the member read carve and
 * the member write carve: both call it with the same MemberRefExpr, the
 * member's logical type and its ordinal, so both reach the SAME view node
 * (aclcur_reg_deref + aclcur_reg_view dedup) — the read and the write of one
 * region name one l-value.
 *
 * @param c_ty  the member's logical type (the view's m_ty)
 * @param c_idx the member ORDINAL in the base record; it is minted into a
 * constant index id, because aclcur_reg_view's chain emits its m_id_idx as a
 * raw OpAccessChain index OPERAND (an id), unlike OpCompositeExtract which
 * takes a literal.
 * @return the view register id, or 0 when the base is not a pointer/deref or
 * construction fails.
 * */
ae2f_inline_f static aclspv_id_t aclexpr_member_view(
		CXCursor		c_mref,
		aclspv_id_t		c_ty,
		aclspv_id_t		c_idx,
		h_aclspv_ctx_t		h_ctx
		) {
	aclspv_id_t REG, PTRVAL, DEREF, IDX;
	aclspv_wrd_t STORAGE;

	ae2f_ifezerr(REG = aclexpr_member_base_ptr(c_mref, h_ctx))
		return 0;

	ae2f_ifezerr(PTRVAL = aclexpr_ptrval(REG, h_ctx))
		return 0;

	STORAGE = aclexpr_ptr_storage(REG, h_ctx);

	ae2f_ifezerr(DEREF = aclcur_reg_deref(PTRVAL, h_ctx))
		return 0;

	/** the member ordinal becomes the constant index operand of the view's
	 * OpAccessChain; see the @param c_idx note above. */
	ae2f_ifezerr(IDX = aclutil_mk_constant_val_id((aclspv_wrd_t)c_idx, h_ctx))
		return 0;

	return aclcur_reg_view(
			c_mref
			, DEREF
			, c_ty
			, IDX
			, STORAGE
			, ACLCUR_REGVIEW_STEP_MEMBER
			, h_ctx);
}

/** the MEMBER view of a member reference whose base is an ADDRESSABLE plain
 * value — a register naming storage (`s.m` for a local/global struct `s`) — or
 * 0 when the base is not one.
 *
 * this is the value-lane counterpart of aclexpr_member_view: where that one
 * roots a DEREF view on a pointer base (`p->m`), this one chains the MEMBER view
 * directly on the base register, whose own m_id is already a pointer to the
 * struct. read and write of one region reach the SAME view (aclcur_reg_view
 * dedup on (parent, step, idx, ty)), so a store through the view untracks the
 * value a read tracks.
 *
 * bounded to a DIRECT DeclRefExpr base: a nested member base (`s.b.c`) has the
 * inner MemberRefExpr there, whose clang_getCursorReferenced is the FieldDecl,
 * not a register, so it stays on the value lane (D3) — the same bound the
 * pointer lane draws.
 *
 * @param c_mref the MemberRefExpr (the view's cursor)
 * @param c_ty   the member's logical type (the view's m_ty)
 * @param c_idx  the member ORDINAL in the base record; minted into a constant
 *               index id because aclcur_reg_view's chain emits m_id_idx as a
 *               raw OpAccessChain index OPERAND (an id), unlike
 *               OpCompositeExtract which takes a literal.
 * @return the view register id, or 0 when the base is not an addressable plain
 * value (a value-only / constant-composite base, per D3) or construction
 * fails.
 * */
ae2f_inline_f static aclspv_id_t aclexpr_member_view_reg(
		CXCursor		c_mref,
		aclspv_id_t		c_ty,
		aclspv_id_t		c_idx,
		h_aclspv_ctx_t		h_ctx
		) {
	aclexpr_opnd_t OPND;
	aclspv_id_t REG, IDX;
	h_aclcur_t p_reg;
	CXCursor BASE;

	OPND = aclexpr_opnd_first_child(c_mref);

	if(!OPND.m_has)
		return 0;

	BASE = aclexpr_expr_unwrap(OPND.m_c);

	/** only a plain variable base is addressable this way; a value-only
	 * base (call result, constant composite) is not. */
	unless(clang_getCursorKind(BASE) == CXCursor_DeclRefExpr)
		return 0;

	ae2f_ifezerr(REG = aclexpr_opnd_reg(BASE, h_ctx))
		return 0;

	ae2f_ifezerr(p_reg = aclcur_get_node(REG, h_ctx))
		return 0;
	ae2f_ifnezerr_strict(p_reg->m_class != ACLCUR_REG)
		return 0;

	ae2f_ifezerr(IDX = aclutil_mk_constant_val_id((aclspv_wrd_t)c_idx, h_ctx))
		return 0;

	return aclcur_reg_view(
			c_mref
			, REG
			, c_ty
			, IDX
			, p_reg->m_d.m_reg.m_storage_class
			, ACLCUR_REGVIEW_STEP_MEMBER
			, h_ctx);
}

/** the aclty pointer type of a register node, 0 when it is not a pointer. */
ae2f_inline_f static aclspv_id_t aclexpr_ptr_ty(
		aclspv_id_t	c_reg,
		h_aclspv_ctx_t	h_ctx
		) {
	const h_aclcur_t p_reg = aclcur_get_node(c_reg, h_ctx);
	const aclty_t* const ae2f_restrict P_TY
		= p_reg ? aclty_find(p_reg->m_ty, h_ctx) : 0;

	if(!P_TY || P_TY->m_class != ACLTY_PTR)
		return 0;

	return P_TY->m_info.m_ptr.m_type;
}

/** a pointer operand is required here: classify what was actually supplied.
 *
 * every carve that will load or store THROUGH an id must pass this before
 * emitting. the deref-write carve did not, and the result was an OpStore
 * through an unrelated id — a module that is structurally wrong rather than
 * diagnosable, which is the worst outcome of the three available.
 *
 * an array operand currently lands here too and is reported as a plain
 * not-a-pointer: decay has not landed yet, so there is nothing more specific
 * to say. that distinction comes back with array-to-pointer decay.
 *
 * @return 1 when the register's type really is a pointer.
 * */
ae2f_inline_f static aclspv_bool_t aclexpr_ptr_require(
		aclspv_id_t	c_reg,
		h_aclspv_ctx_t	h_ctx
		) {
	const h_aclcur_t p_reg = aclcur_get_node(c_reg, h_ctx);
	const aclty_t* const ae2f_restrict P_TY
		= p_reg ? aclty_find(p_reg->m_ty, h_ctx) : 0;

	if(P_TY && P_TY->m_class == ACLTY_PTR)
		return 1;

	{
		const char MSG[] = "[aclexpr] a pointer operand is required here";

		if(h_ctx->m_diag)
			(void)acldiag_push_msg(
					h_ctx->m_diag
					, ACLSPV_DIAG_CLASS_REJECT
					, ACLSPV_DIAG_SEVERITY_ERR
					, ACLSPV_DIAG_CODE_NOT_A_POINTER
					, (aclspv_diagelm_idx_t)0xFFFFFFFFu
					, MSG
					, (aclspv_wrd_t)(sizeof(MSG) - 1u));
	}
	_aclctx_err(h_ctx, ACLSPV_COMPILE_REJECT);
	return 0;
}

/**
 * pointer arithmetic (`p + n`, `p - n`, `p - q`, `p += n`, `++p`, `--p`) is
 * refused under the LOGICAL addressing model: pointers are plain ids there,
 * with no address to offset. This is a deliberate rejection of the language
 * model, not a missing carve, hence a dedicated error code.
 *
 * a PHYSICAL model gives the pointer an address and a size, so the same
 * expression is carved there (`OpPtrAccessChain` | `OpPtrDiff`) — the
 * callers test the model themselves and this one only refuses where no
 * instruction exists. the ACLTY_PTR class test is what keeps ordinary
 * integer / float arithmetic from false-positiveing.
 *
 * @return non-zero when c_ty is a pointer AND no step exists for it — the
 * caller must then fail its carve.
 * */
ae2f_inline_f static aclspv_bool_t aclexpr_ptr_arith_fatal(
		aclspv_id_t	c_ty,
		h_aclspv_ctx_t	h_ctx
		) {
	const aclty_t* const ae2f_restrict P_TY
		= c_ty ? aclty_find(c_ty, h_ctx) : 0;

	/** an ACLTY_ARR operand is not classified: decay has not landed, so an
	 * array in arithmetic still passes through here rather than being
	 * refused. array-to-pointer decay brings the check back. */
	unless(P_TY && P_TY->m_class == ACLTY_PTR)
		return 0;

	/** a PHYSICAL model spells the step, so there is nothing to refuse. */
	if(s_aclcfg_get_ptrsz(h_ctx))
		return 0;

	ae2f_ifezerr(aclctx_add_capability_by_flag(h_ctx, SpvCapabilityAddresses))
		return 0;

	{
		const char MSG[] =
			"[aclexpr] pointer arithmetic needs a PHYSICAL addressing model: "
			"a LOGICAL pointer is an abstract handle with no size to offset";

		if(h_ctx->m_diag)
			(void)acldiag_push_msg(
					h_ctx->m_diag
					, ACLSPV_DIAG_CLASS_REJECT
					, ACLSPV_DIAG_SEVERITY_ERR
					, ACLSPV_DIAG_CODE_POINTER_ARITHMETIC
					, (aclspv_diagelm_idx_t)0xFFFFFFFFu
					, MSG
					, (aclspv_wrd_t)(sizeof(MSG) - 1u));
	}
	_aclctx_err(h_ctx, ACLSPV_COMPILE_REJECT);
	return 1;
}

#endif
