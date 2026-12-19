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

#include "../by_cursor.h"
#include "../struct/mbr.h"
#include "../struct.h"
#include "../fn.h"
#include "../ptr.h"
#include "../arr.h"

#include "./simd.h"
#include "./nbar.h"
#include "./event.h"
#include "./accel.h"
#include "./img.h"

#include <aclty.h>
#include <aclval/spec.h>

#include <util/log.h>

#if	1
#include <aclattr/storage_class.h>
#include <aclattr/visit_all.h>
#include <aclattr/matmgr.h>
#include <aclattr/arr_stride.h>
#include <aclattr/specid.h>
#endif

#include <aclctx/err.h>

typedef struct {
	h_aclspv_ctx_t			m_ctx;
	aclty_add_struct_mbr_t*		m_add_struct_mbr;
	const aclty_mk_by_cursor_info_t* ae2f_restrict m_info;

	aclspv_id_t			m_struct;
} field_visit_t;

static enum CXChildVisitResult s_field_visit(CXCursor c, ae2f_unused CXCursor c_par, CXClientData ae2f_restrict h) {
	field_visit_t* ae2f_restrict h_visit = h;
	aclspv_id_t TYID;
	CXType TY;
	aclty_t* ae2f_restrict FIELD_PTR;

	ae2f_ifnezerr_strict(clang_getCursorKind(c) != CXCursor_FieldDecl) {
		return CXChildVisit_Continue;
	}

	TY = clang_getCursorType(c);
	TYID = aclty_mk_by_cursor(
			c
			, TY
			, h_visit->m_ctx
			, h_visit->m_info
			);

	/** a failed type must not reach the member: 0 is builtin void, not a
	 * type this field can carry. the visitor cannot report a value, so it
	 * stops the walk and leaves the reason in the context. */
	ae2f_ifezerr(TYID) {
		_aclctx_err(h_visit->m_ctx, ACLSPV_COMPILE_UNHANDLED);
		return CXChildVisit_Break;
	}

	FIELD_PTR = aclty_find(h_visit->m_struct, h_visit->m_ctx);

	ae2f_ifezerr(FIELD_PTR) {
		_aclctx_err(h_visit->m_ctx, ACLSPV_COMPILE_PRM_INVAL_NIL);
		return CXChildVisit_Break;
	}

	/** the member's matrix major order is the FIELD's, so it is read here
	 * where the declaration is still in hand, and handed to the add — the
	 * matrix memory shape is a member decoration, decided there. */
	ae2f_ifezerr(h_visit->m_info->m_add_struct_mbr(
			FIELD_PTR
			, TYID
			, aclattr_matmgr_row(c, TY)
			, h_visit->m_ctx)) {
		_aclctx_err(h_visit->m_ctx, ACLSPV_COMPILE_UNHANDLED);
		return CXChildVisit_Break;
	}

	return CXChildVisit_Continue;
}

/** build an array whose step is the DECLARATION's when it names one.
 *
 * `aclspv_arr_stride(n)` overrides the layout's derived step: the host side of
 * a buffer may pack its elements differently than std430 | std140 would, and
 * then only the declaration knows the stride.
 * */
static aclspv_id_t s_mk_arr(
		const aclspv_id_t		c_type_elm,
		const aclconst_specsz		c_num,
		const aclspv_wrdcount_t		c_align,
		const CXCursor			c_cursor,
		const CXType			c_ty,
		h_aclspv_ctx_t			h_ctx
		) {
	return aclty_mk_arr4(
			c_type_elm
			, c_num
			, c_align
			, aclattr_find_arr_stride(c_cursor, c_ty, h_ctx)
			, h_ctx);
}

static aclspv_id_t s_mk_arr_spec(
		const aclspv_id_t	c_type_elm,
		const aclspv_id_t	c_num,
		const aclspv_wrdcount_t	c_align,
		const CXCursor		c_cursor,
		const CXType		c_ty,
		h_aclspv_ctx_t		h_ctx
		) {
	aclconst_specsz N;

	N.m_id = c_num;
	N.m_lit.m_max = 0;

	return s_mk_arr(c_type_elm, N, c_align, c_cursor, c_ty, h_ctx);
}

static aclspv_id_t s_helper2(
		const CXCursor		c_cursor,
		const CXType		c_ty,
		const h_aclspv_ctx_t	h_ctx,
		const aclty_mk_by_cursor_info_t* ae2f_restrict rd_info
		) {
	const CXCursor	TYPEDEF	= clang_getTypeDeclaration(c_ty);
	const CXType	TYPE = clang_getCanonicalType((c_ty));

	{
		const aclspv_id_t D = s_simd(TYPE, c_cursor, h_ctx);
		if(D) return D;
	}

#if	__ACLSPV_MATRIX
	{
		const aclspv_id_t M = s_mat(TYPE, c_cursor, h_ctx, rd_info);
		if(M) return M;
	}
#endif

	/** an `aclspv_nbar` declaration is opaque: it is the named-barrier type,
	 * not the void pointer c spells it as. */
	{
		const aclspv_id_t N = s_nbar(TYPE, c_cursor, h_ctx);
		if(N) return N;
	}

	/** an `aclspv_event` declaration is opaque: it is the event type, not the
	 * void pointer c spells it as. */
	{
		const aclspv_id_t E = s_event(TYPE, c_cursor, h_ctx);
		if(E) return E;
	}

	/** an `aclspv_accel_struct_khr` declaration is opaque: it is the acceleration
	 * structure type, not the void pointer c spells it as. */
	{
		const aclspv_id_t A = s_accel(TYPE, c_cursor, h_ctx);
		if(A) return A;
	}

	/** an `aclspv_untyped_ptr(storage)` carrier is an untyped pointer; it
	 * must be tried before the image marker because it also carries one. */
	{
		const aclspv_id_t U = s_untyped_ptr(c_ty, c_cursor, h_ctx);
		if(U) return U;
	}

	/** an `aclspv_img(...)` declaration is the opaque image type, not the
	 * struct carrier c spells it as. */
	{
		const aclspv_id_t I = s_img(c_ty, c_cursor, h_ctx);
		if(I) return I;
	}

	/** an `aclspv_sampler` declaration is the opaque sampler, not the void
	 * pointer handle c spells it as. */
	{
		const aclspv_id_t S = s_sampler(c_ty, c_cursor, h_ctx);
		if(S) return S;
	}

	/** an `aclspv_sampled_img` declaration wraps exactly one image type. */
	{
		const aclspv_id_t SI = s_sampled_img(c_ty, c_cursor, h_ctx);
		if(SI) return SI;
	}

	/** an `aclspv_vme_img` declaration wraps one image type as the Intel VME
	 * image type. the Intel lane is opt-in: with it off there is no VME type to
	 * make, and the marker is an ordinary comment. */
#if	__ACLSPV_SUPPORT_INTEL
	{
		const aclspv_id_t VI = s_vme_img(c_ty, c_cursor, h_ctx);
		if(VI) return VI;
	}
#endif

	switch((aclspv_cxtykind_t)TYPE.kind) {
		case CXType_Record:
			{
				field_visit_t	VST;
				VST.m_info = rd_info;

				switch((aclspv_cxcurkind_t)clang_getCursorKind(c_cursor)) {
					case CXCursor_UnionDecl:
						VST.m_add_struct_mbr = aclty_add_struct_mbr_un;
						break;
					case CXCursor_StructDecl:
						VST.m_add_struct_mbr = rd_info->m_add_struct_mbr;
						break;
					default:
						return 0;
				}

				VST.m_ctx = h_ctx;
				VST.m_struct = aclty_cfg_struct(h_ctx);

				{
					aclty_t* const ae2f_restrict P
						= aclty_find(VST.m_struct, h_ctx);

					ae2f_ifezerr(P) return 0;

					if(clang_getCursorKind(c_cursor) == CXCursor_UnionDecl)
						P->m_field0 |= ACLTY_STRUCT_FIELD0_UNION;
				}

				clang_visitChildren(
						c_cursor
						, s_field_visit
						, &VST
						);

				{
					const aclty_t* const ae2f_restrict r
					= aclty_build_struct(
							VST.m_struct
							, h_ctx);

					ae2f_ifneznrm(r)
						return r->m_type_id;
				}

				return 0;
			}

		case CXType_FunctionProto:
			{
				const CXType CANONICAL	= TYPE; /** clang_getCanonicalType(TYPE); */
				return aclty_mk_fn1(
						c_cursor
						, CANONICAL
						, h_ctx);
			}

		case CXType_FunctionNoProto:
			{
				const CXType RET	= clang_getResultType(TYPE);
				const aclspv_id_t RETID	= aclty_mk_by_cursor(c_cursor, RET, h_ctx, rd_info);
				return aclty_mk_fn(RETID, h_ctx);
			}

		case CXType_LValueReference:
		case CXType_RValueReference:
			{
				/** a reference is modelled as a pointer to the referred
				 * object. copy/move constructor parameters land here. */
				const CXType REF = clang_getNonReferenceType(c_ty);
				const aclspv_id_t ELMID = aclty_mk_by_cursor(
						c_cursor, REF, h_ctx, rd_info);

				ae2f_expected_but_else(ELMID)
					return 0;

				return aclty_mk_ptr(ELMID, SpvStorageClassFunction, h_ctx);
			}

		case CXType_Pointer:
			{
				const CXType ELM	= clang_getPointeeType(c_ty);
				enum SpvStorageClass_	SCLASS;
				struct aclattr_storage_class_t STORAGE;
				aclspv_id_t		ELMID;

				STORAGE.m_ctx = h_ctx;
				STORAGE.m_storage = (aclspv_wrd_t)SpvStorageClassMax;

				/** the marker may sit on the parameter, on the typedef that
				 * names the pointer, or several typedefs down. one traversal
				 * covers all of them; reading only `TYPEDEF` and the cursor
				 * missed a pointer spelled through a typedef. */
				aclattr_visit_all(
						c_cursor
						, c_ty
						, s_attr_storage_class
						, &STORAGE);

				SCLASS = (enum SpvStorageClass_)STORAGE.m_storage;

				SCLASS = SCLASS == SpvStorageClassMax ? SpvStorageClassFunction : SCLASS;

				/** the pointee is built FOR the storage this pointer names:
				 * that is where a type checks whether it may live there at
				 * all, so a buffer pointee holding an opaque type is refused
				 * while it is being built rather than after the fact. */
				{
					aclty_mk_by_cursor_info_t INFO = *rd_info;

					INFO.m_storage = SCLASS;

					ELMID = aclty_mk_by_cursor(
							c_cursor, ELM, h_ctx, &INFO);
				}

				ae2f_ifnezerr_strict(!ELMID)
					return 0;

				return aclty_mk_ptr(ELMID, SCLASS, h_ctx);
			}

		case CXType_IncompleteArray:
			{
				aclspv_wrd_t	SPECID;
				struct aclattr_specid_t SSPECID;
				const CXType ELM		= clang_getArrayElementType(c_ty);
				const aclspv_id_t	ELMID = aclty_mk_by_cursor(c_cursor, ELM, h_ctx, rd_info);

				SSPECID.m_ctx = h_ctx;
				SSPECID.m_specid = 0xFFFFFFFF;
				clang_visitChildren(TYPEDEF, s_attr_specid, &SSPECID);
				clang_visitChildren(c_cursor, s_attr_specid, &SSPECID);
				SPECID = SSPECID.m_specid;

				/** a runtime array of opaque handles is a runtime descriptor
				 * array: UniformConstant only, and only the unsized form. */
				if(aclty_is_opaque_resource(ELMID, h_ctx)) {
					unless(rd_info->m_storage == SpvStorageClassUniformConstant) {
						err_puts("[cxtp] a runtime opaque array must live in UniformConstant");
						_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
						return 0;
					}

					if(SPECID != 0xFFFFFFFF) {
						err_puts("[cxtp] a spec-length runtime opaque array is not supported");
						_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
						return 0;
					}
				}

				if(SPECID ^ 0xFFFFFFFF) {
					/** specid */
					aclspv_id_t SPECID_WRD = aclval_cfg_spec_i32(
							SPECID, 1, h_ctx);
					unless(SPECID_WRD)
						SPECID_WRD = aclval_cfg_spec_i64(
								SPECID, 1, h_ctx);

					ae2f_expected_but_else(SPECID_WRD) {
						_aclctx_err(h_ctx, ACLSPV_COMPILE_PRM_INVAL_NIL);
						return 0; /** not found */
					}

					return s_mk_arr_spec(
							ELMID
							, SPECID_WRD
							, rd_info->m_array_stride
							, c_cursor
							, c_ty
							, h_ctx
							);
				}

				{
					aclconst_specsz C;
					C.m_id = 0;
					C.m_lit.m_max = 0;
					return s_mk_arr(
							ELMID
							, C
							, rd_info->m_array_stride
							, c_cursor
							, c_ty
							, h_ctx
							);
				}

#undef	SPECID
			}

		case CXType_ConstantArray:	/** array */
			{
				const CXType ELM		= clang_getArrayElementType(c_ty);
				register const aclspv_swrd2_t _ELMCOUNT	= clang_getNumElements(TYPE);
				register const aclspv_wrd_t ELMCOUNT	= 
					ae2f_bll_sel_bool_naive1(
							aclspv_wrd_t
							, ((_ELMCOUNT)) >> 32
							, 0 
							,(aclspv_wrd_t)_ELMCOUNT
							);

				const aclspv_id_t	ELMID = aclty_mk_by_cursor(c_cursor, ELM, h_ctx, rd_info);
				aclspv_wrd_t	SPECID;
				struct aclattr_specid_t SSPECID;

				SSPECID.m_ctx = h_ctx;
				SSPECID.m_specid = 0xFFFFFFFF;
				clang_visitChildren(TYPEDEF, s_attr_specid, &SSPECID);
				clang_visitChildren(c_cursor, s_attr_specid, &SSPECID);
				SPECID = SSPECID.m_specid;

				if(aclty_is_opaque_resource(ELMID, h_ctx)) {
					unless(rd_info->m_storage == SpvStorageClassUniformConstant) {
						err_puts("[cxtp] an opaque descriptor array must live in UniformConstant");
						_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
						return 0;
					}

					if(SPECID != 0xFFFFFFFF) {
						err_puts("[cxtp] an opaque descriptor array must have a fixed length");
						_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
						return 0;
					}
				}

				if(SPECID != 0xFFFFFFFF) {
					/** specid */
					aclspv_id_t SPECID_WRD = aclval_cfg_spec_i32(
							SPECID, ELMCOUNT, h_ctx);
					unless(SPECID_WRD)
						SPECID_WRD = aclval_cfg_spec_i64(
								SPECID, ELMCOUNT, h_ctx);

					ae2f_ifezerr(SPECID_WRD) {
						_aclctx_err(h_ctx, ACLSPV_COMPILE_PRM_INVAL_NIL);
						return 0; /** not found */
					}

					return s_mk_arr_spec(
							ELMID
							, SPECID_WRD
							, rd_info->m_array_stride
							, c_cursor
							, c_ty
							, h_ctx
							);
				}

				{
					register aclconst_specsz C;
					C.m_id = 0;
					C.m_lit.m_max = ELMCOUNT;
					return s_mk_arr(
							ELMID
							, C
							, rd_info->m_array_stride
							, c_cursor
							, c_ty
							, h_ctx
							);
				}
			}

		default:
			return 0;
	}

	ae2f_unreachable();
}

aclspv_id_t aclty_mk_by_cursor(
		const CXCursor		c_cursor,
		const CXType		c_type,
		const h_aclspv_ctx_t	h_ctx,
		const aclty_mk_by_cursor_info_t* ae2f_restrict	rd_info
		) {
	const aclspv_id_t R0	= s_helper2(c_cursor, c_type, h_ctx, rd_info);
	const aclspv_id_t R1	= R0 ? R0 : s_helper2(clang_getCanonicalCursor(c_cursor), c_type, h_ctx, rd_info);
	const aclspv_id_t R	= R1 ? R1 : s_helper2(clang_getTypeDeclaration(c_type), c_type, h_ctx, rd_info);

	if(R)
		return R;

	/** a typedef cursor (`clang_getTypeDeclaration` on a typedef name) does
	 * not name the underlying record, so a compound type spelled through a
	 * typedef (e.g. `pair_t*`) would lose its record here. fall back to the
	 * canonical spelling's declaration, which is the real Struct/Union decl.
	 *
	 * the CANONICAL type is what `s_helper2` must be handed: passing the
	 * typedef spelling again leaves `kind` at `CXType_Typedef`, so a pointer
	 * spelled through a typedef (`typedef u32* p_t; typedef p_t q_t;`) never
	 * reaches the `CXType_Pointer` branch and the storage class is lost. */
	{
		const CXType CANON = clang_getCanonicalType(c_type);

		if((aclspv_cxtykind_t)CANON.kind != (aclspv_cxtykind_t)c_type.kind)
			return s_helper2(clang_getTypeDeclaration(CANON), CANON, h_ctx, rd_info);
	}

	return 0;
}

aclspv_id_t aclty_mk_img_by_cursor(
		const CXCursor		c_cursor,
		const CXType		c_type,
		const h_aclspv_ctx_t	h_ctx
		) {
	return s_img(clang_getCanonicalType(c_type), c_cursor, h_ctx);
}

aclspv_id_t aclty_mk_untyped_data_by_cursor(
		const CXCursor		c_cursor,
		const CXType		c_type,
		const h_aclspv_ctx_t	h_ctx
		) {
	const CXType CANON = clang_getCanonicalType(c_type);
	struct aclattr_untyped_ptr_marker_t U;
	struct s_aclty_img_carrier_t C;
	aclty_mk_by_cursor_default_t CFG;
	aclspv_id_t DT;

	U = aclattr_get_untyped_ptr(c_cursor, c_type, h_ctx);

	unless(U.m_any)
		return 0;

	if(U.m_malformed || U.m_storage >= (aclspv_wrd_t)SpvStorageClassMax) {
		err_puts("[cxtp::img] aclspv_untyped_ptr has an invalid storage class");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 0;
	}

	/** an image carrier keeps its image type as the data type. */
	DT = s_img(c_type, c_cursor, h_ctx);
	if(DT)
		return DT;

	/** a plain void* is a generic untyped pointer with no data type. */
	if(CANON.kind == CXType_Pointer
			&& clang_getPointeeType(CANON).kind == CXType_Void)
		return 0;

	unless(CANON.kind == CXType_Record) {
		err_puts("[cxtp::img] aclspv_untyped_ptr needs void*, an image, or a single-member struct");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 0;
	}

	{
		const CXCursor REC = clang_getTypeDeclaration(CANON);

		unless(clang_getCursorKind(REC) == CXCursor_StructDecl) {
			err_puts("[cxtp::img] an aclspv_untyped_ptr carrier must be a struct");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
			return 0;
		}

		C.m_num = 0;
		C.m_field = clang_getNullCursor();
		(void)clang_visitChildren(REC, s_aclty_img_field, &C);
	}

	unless(C.m_num == 1) {
		err_puts("[cxtp::img] a generic aclspv_untyped_ptr carrier needs one member");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 0;
	}

	/** no storage class and no layout to name: leave both ABSENT so the
	 * fallback applies inside `aclty_mk_by_cursor_default3`. */
	CFG = aclty_mk_by_default_default(h_ctx);
	CFG.m_storage_class = SpvStorageClassMax;
	CFG.m_layout = ACLSPV_LAYOUT_MAX;
	DT = aclty_mk_by_cursor_default3(
			C.m_field
			, clang_getCursorType(C.m_field)
			, h_ctx
			, CFG);

	unless(DT && !h_ctx->m_err) {
		err_puts("[cxtp::img] an aclspv_untyped_ptr member has no type");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 0;
	}

	return DT;
}
