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

#include "../implutil.h"
#include <aclctx/err.h>

#include "../dcr.h"
#include "../dcr/util.h"

#include <ae2f/pat/dbg.h>

#include "./mbr.h"

/*** STRUCT MEMBER ***/

/** 1 when the member is an opaque resource handle or a descriptor array of
 * them. Vulkan forbids both inside an OpTypeStruct, whatever the storage. */
static aclspv_bool_t s_is_opaque_member(
		const aclspv_id_t	c_id,
		const h_aclspv_ctx_t	h_ctx
		) {
	aclty_t* ae2f_restrict p;

	if(aclty_is_opaque_resource(c_id, h_ctx))
		return 1;

	p = aclty_find(c_id, h_ctx);

	return p && p->m_class == ACLTY_ARR && aclty_is_nopod(c_id, h_ctx);
}

/** the base alignment a member takes under STD140.
 *
 * std140 pads the base alignment of a STRUCTURE, an ARRAY and a MATRIX up
 * to that of a vec4; a scalar or a vector keeps the alignment its own type
 * carries (a vec3 is already a vec4 slot, a vec2 is not). the answer belongs
 * to THIS layout: the member type's `m_alignof` is a property of the type
 * and is never rewritten here — the same type may sit in a std430 struct
 * next to this one. */
static aclspv_wrd_t s_std140_mbr_align(
		const aclspv_id_t	c_id,
		const aclspv_wrd_t	c_align,
		h_aclspv_ctx_t		h_ctx
		) {
	const aclty_t* ae2f_restrict p = aclty_find(c_id, h_ctx);

	unless(p)
		return c_align;

	switch((aclspv_wrd_t)p->m_class) {
		case ACLTY_STRUCT:
		case ACLTY_ARR:
		case ACLTY_MAT:
			return c_align > 16 ? c_align : 16;

		case ACLTY_VEC:
		default:
			return c_align;
	}
}

ae2f_ccpure static aclty_t* s_get_last_mbr(aclty_t* ae2f_restrict rd_mbr, h_aclspv_ctx_t h_ctx) {
	while(rd_mbr->m_info.m_struct_mbr.m_nxt)
	{
		rd_mbr = &__get_type_uniques(h_ctx)[(rd_mbr->m_info.m_struct_mbr.m_nxt)];
	}

	return rd_mbr;
}


aclty_t* aclty_cfg_struct_mdcr1(aclspv_id_t c_id, SpvDecoration c_decor, h_aclspv_ctx_t h_ctx) {
	aclty_t* ae2f_restrict cxtp = aclty_find(c_id, h_ctx);
	return ae2f_expected(cxtp) ? aclty_cfg_struct_mdcr(cxtp, c_decor, h_ctx) : 0;
}

ae2f_ccpure aclty_t* aclty_get_struct_mbr(
		aclty_t* ae2f_restrict rdwr_struct,
		aclspv_wrd_t c_idx,
		h_aclspv_ctx_t h_ctx) {
	aclty_t* ae2f_restrict R;

	ae2f_ifnezerr_strict(rdwr_struct->m_info.m_struct.m_num_mbr <= c_idx)
		return 0;

	R = &__get_type_uniques(h_ctx)[rdwr_struct->m_info.m_struct.m_mbr];

	while(R->m_class == ACLTY_STRUCT_MBR)
	{
		if(R->m_info.m_struct_mbr.m_idx == c_idx)
			return R;

		R = &__get_type_uniques(h_ctx)[(R->m_info.m_struct_mbr.m_nxt)];
	}

	/** UNLIKELY */
	ae2f_ifnezerr_strict(1) {
		_aclctx_err(h_ctx, ACLSPV_COMPILE_CXTP_STRUCT_MBR_NUM_IS_LYING);
		return 0;
	} else {
		ae2f_unreachable();
	}
}

aclty_t* aclty_struct_add_mbr(aclty_t* ae2f_restrict rdwr_struct, aclspv_id_t c_id, h_aclspv_ctx_t h_ctx) {
	aclty_t* ae2f_restrict r, * ae2f_restrict r2;
	const aclspv_wrd_t	pad = (aclspv_wrd_t)(rdwr_struct - __get_type_uniques(h_ctx));

	ae2fpat_assertassumeunless(rdwr_struct) {
		_aclctx_err(h_ctx, ACLSPV_COMPILE_PRM_INVAL_NIL);
		return 0;
	}

	ae2fpat_assertassumeunless(rdwr_struct->m_class == ACLTY_STRUCT) {
		_aclctx_err(h_ctx, ACLSPV_COMPILE_CXTP_TYINVL_STRUCT_DCR);
		return 0;
	}

	{
		struct __ret	ID;
		aclty_t	TAR;

		aclmemzero(&TAR, sizeof(TAR));

		TAR.m_class				= ACLTY_STRUCT_MBR;
		TAR.m_info.m_struct_mbr.m_id_mbr	= c_id;
		TAR.m_info.m_struct_mbr.m_idx		= rdwr_struct->m_info.m_struct.m_num_mbr++;

		ID = s_ret_new(h_ctx, &TAR, h_ctx->m_id++, 0);
		rdwr_struct = &__get_type_uniques(h_ctx)[pad];

		ae2f_ifezerr(ID.m_id) {
			(void)--rdwr_struct->m_info.m_struct.m_num_mbr;
			return 0;
		}

		r = aclty_find(ID.m_id, h_ctx);
		assert(r->m_type_id == ID.m_id);
	}

	if(!rdwr_struct->m_info.m_struct.m_mbr) {
		rdwr_struct->m_info.m_struct.m_mbr = (aclspv_wrd_t)(r - __get_type_uniques(h_ctx));
		return r;
	}

	r2 = s_get_last_mbr(&__get_type_uniques(h_ctx)[rdwr_struct->m_info.m_struct.m_mbr], h_ctx);
	r2->m_info.m_struct_mbr.m_nxt = (aclspv_wrd_t)(r - __get_type_uniques(h_ctx));

	ae2f_ifnezerr_strict(r2->m_info.m_struct_mbr.m_idx + 1 != r->m_info.m_struct_mbr.m_idx) {
		err_prefix(a);
		err_call((void), fprintf(stderr, "struct member num is lying: %u %u\n"
					, r2->m_info.m_struct_mbr.m_idx + 1
					, r->m_info.m_struct_mbr.m_idx));
		_aclctx_err(h_ctx, ACLSPV_COMPILE_CXTP_STRUCT_MBR_NUM_IS_LYING);
		return 0;
	}

	return r;
}


aclty_t* aclty_cfg_struct_mdcr(aclty_t* ae2f_restrict rdwr_mbr, SpvDecoration c_decor, h_aclspv_ctx_t h_ctx) {
	aclty_t*	r = 0;
	aclspv_wrd_t pad = (aclspv_wrd_t)(rdwr_mbr - __get_type_uniques(h_ctx));

	ae2fpat_assertassumeunless(rdwr_mbr) {
		_aclctx_err(h_ctx, ACLSPV_COMPILE_PRM_INVAL_NIL);
		return 0;
	}

	ae2fpat_assertassumeunless(rdwr_mbr->m_class == ACLTY_STRUCT_MBR) {
		_aclctx_err(h_ctx, ACLSPV_COMPILE_CXTP_TYINVL_STRUCT_DCR);
		return 0;
	}

	if(rdwr_mbr->m_info.m_struct_mbr.m_dcr) {
		aclty_t* g;
		if((g = aclty_get_dcr(
						&__get_type_uniques(h_ctx)[rdwr_mbr->m_info.m_struct_mbr.m_dcr]
						, (aclspv_wrd_t)c_decor
						, h_ctx)))
			return g;
	}

	{
		struct __ret ID;
		aclty_t TAR;
		aclmemzero(&TAR, sizeof(TAR));

		TAR.m_class	= ACLTY_DCR;
		TAR.m_info.m_dcr.m_op		= (aclspv_wrd_t)c_decor;
		TAR.m_info.m_dcr.m_nxt		= 0;

		ID = s_ret_new(h_ctx, &TAR, h_ctx->m_id++, 0);
		rdwr_mbr = &__get_type_uniques(h_ctx)[pad];

		unless(ID.m_id)	return 0;
		r = aclty_find(ID.m_id, h_ctx);
	}

	ae2f_ifezerr(r)	return 0;

	++rdwr_mbr->m_info.m_struct_mbr.m_num_dcr;
	unless(rdwr_mbr->m_info.m_struct_mbr.m_dcr) {
		rdwr_mbr->m_info.m_struct_mbr.m_dcr = (aclspv_wrd_t)(r - __get_type_uniques(h_ctx));
		return r;
	}

	return s_dcr_insert_invoke(
			(aclspv_wrd_t)c_decor
			, r
			, &(__get_type_uniques(h_ctx)[rdwr_mbr->m_info.m_struct_mbr.m_dcr])
			, h_ctx
			);
}


void aclty_free_struct_mbr(aclty_t* ae2f_restrict fini, h_aclspv_ctx_t h_ctx) {
	do {
		fini->m_class = ACLTY_RESERVED;
		if(fini->m_info.m_struct_mbr.m_dcr)
			aclty_free_dcr(&__get_type_uniques(h_ctx)[fini->m_info.m_struct_mbr.m_dcr], h_ctx);

		fini = &__get_type_uniques(h_ctx)[fini->m_info.m_struct_mbr.m_nxt];
	} while(fini->m_class == ACLTY_STRUCT_MBR);
}

#include <aclconst/align.h>

/** the vector type whose size is the stride of one matrix step. */
static aclspv_id_t s_mat_stride(
		const aclty_t* const ae2f_restrict P_MAT,
		const aclspv_bool_t c_row,
		h_aclspv_ctx_t h_ctx
		) {
	/** column-major steps a column, row-major steps a row — so the row-major
	 * stride is the width of one ROW vector. */
	return aclty_mk_vec(
			P_MAT->m_info.m_mat.m_type
			, c_row
				? P_MAT->m_info.m_mat.m_num_cols
				: P_MAT->m_info.m_mat.m_num_rows
			, h_ctx);
}

/** decorate the member just added when it is a matrix.
 *
 * SPIR-V puts a matrix's memory shape on the MEMBER: `MatrixStride` is the
 * distance between steps, and `RowMajor` says the order is not the default
 * column-major. an array of matrices takes the same decorations.
 *
 * this runs here, next to the member's Offset, because that is where the member
 * node and its decoration list belong to this struct — decorating from the
 * caller after the add lands in the struct's own list instead.
 * */
static aclspv_bool_t s_cfg_mbr_mat(
		const aclspv_id_t		c_id_struct,
		const aclspv_wrd_t		c_idx,
		aclspv_id_t			c_mbr_ty,
		const aclspv_bool_t		c_row,
		h_aclspv_ctx_t			h_ctx
		) {
	const aclspv_id_t	ID_STRUCT = c_id_struct;
	const aclspv_wrd_t	IDX = c_idx;
	aclspv_id_t		ID_ELEM;
	aclty_t* ae2f_restrict	S;
	aclty_t* ae2f_restrict	M;
	aclty_t* ae2f_restrict	P;
	aclspv_id_t		STRIDE_TY;
	aclspv_wrd_t		STRIDE;

	/** a builtin member type has no node: it is never a matrix. */
	P = aclty_find(c_mbr_ty, h_ctx);

	unless(P)
		return 1;

	if(P->m_class == ACLTY_ARR) {
		ae2f_ifezerr(ID_ELEM = P->m_info.m_arr.m_type)
			return 0;

		P = aclty_find(ID_ELEM, h_ctx);

		unless(P)
			return 1;
	}

	unless(P->m_class == ACLTY_MAT)
		return 1;

	/** an opaque matrix has no stride to describe. */
	if(P->m_info.m_mat.m_coop)
		return 1;

	ae2f_ifezerr(STRIDE_TY = s_mat_stride(P, c_row, h_ctx))
		return 0;

	STRIDE = aclty_getsize(STRIDE_TY, h_ctx).m_lit.m_wrd;

	/** column-major is the SPIR-V default, so only the other order is named.
	 * every decoration may grow the arena: re-fetch on each step. */
	if(c_row) {
		aclty_t* ae2f_restrict D;

		ae2f_ifezerr(S = aclty_find(ID_STRUCT, h_ctx))		return 0;
		ae2f_ifezerr(M = aclty_get_struct_mbr(S, IDX, h_ctx))	return 0;

		ae2f_ifezerr(D = aclty_cfg_struct_mdcr(M, SpvDecorationRowMajor, h_ctx))
			return 0;

		D->m_info.m_dcr.m_num_oprnd = 0;
	}

	{
		aclty_t* ae2f_restrict D;

		ae2f_ifezerr(S = aclty_find(ID_STRUCT, h_ctx))		return 0;
		ae2f_ifezerr(M = aclty_get_struct_mbr(S, IDX, h_ctx))	return 0;

		ae2f_ifezerr(D = aclty_cfg_struct_mdcr(M, SpvDecorationMatrixStride, h_ctx))
			return 0;

		D->m_info.m_dcr.m_num_oprnd = 1;
		D->m_info.m_dcr.m_oprnd[0] = STRIDE;
	}

	return 1;
}

/** grow as struct */
#if	1
aclty_t* aclty_add_struct_mbr_std430(
		aclty_t* ae2f_restrict rdwr_struct,
		aclspv_id_t c_id,
		const aclspv_bool_t c_row,
		h_aclspv_ctx_t h_ctx) {
	aclty_t* ae2f_restrict mbr;
	aclspv_wrd_t pad = (aclspv_wrd_t)(rdwr_struct - __get_type_uniques(h_ctx));

	aclspv_wrd_t new_algn = aclty_getalign(c_id, h_ctx);
	aclconst_specsz new_sz = aclty_getsize(c_id, h_ctx);
	aclspv_id_t id_mbr;

	/** an opaque resource handle or descriptor array cannot sit in a struct. */
	if(s_is_opaque_member(c_id, h_ctx)) {
		err_puts("an opaque resource cannot be a struct member");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 0;
	}

	/** an opaque member poisons the struct: a type with no memory layout
	 * cannot sit in one. */
	if(aclty_is_nopod(c_id, h_ctx)) {
		ae2f_ifnezerr_strict(rdwr_struct->m_field0 >> ACLTY_FIELD0_OFF_NOPOD & 1) {
			err_puts("it is already not pod.");
			return 0;
		}

		rdwr_struct->m_field0 |= ACLTY_FIELD0_NOPOD;
	}

	/** every call that mints a type or a constant may GROW the arena and move
	 * every node. an `aclty_t*` is a BORROWED view: after such a call the node
	 * is taken again from `pad` (the struct) or from `id_mbr` (the member). */
	{
		const aclspv_wrd_t algn = rdwr_struct->m_alignof < new_algn
			? new_algn
			: rdwr_struct->m_alignof;
		aclconst_specsz sz;

		rdwr_struct->m_alignof = algn;

		sz = aclconst_alignup1(rdwr_struct->m_sizeof, algn, h_ctx);
		rdwr_struct = &__get_type_uniques(h_ctx)[pad];
		rdwr_struct->m_sizeof = sz;
	}

	{
		const aclspv_id_t	C_ID_STRUCT = rdwr_struct->m_type_id;
		const aclspv_wrd_t	C_IDX
			= (aclspv_wrd_t)(rdwr_struct->m_info.m_struct.m_num_mbr);

		ae2f_ifezerr(mbr = aclty_struct_add_mbr(rdwr_struct, c_id, h_ctx))
			return 0;

		/** the member is a node in the SAME arena: keep its id, not the
		 * pointer, across the matrix decoration below. */
		id_mbr = mbr->m_type_id;

		ae2f_ifezerr(s_cfg_mbr_mat(C_ID_STRUCT, C_IDX, c_id, c_row, h_ctx))
			return 0;
	}

	rdwr_struct = &__get_type_uniques(h_ctx)[pad];
	ae2f_ifezerr(mbr = aclty_find(id_mbr, h_ctx))
		return 0;

	mbr->m_info.m_struct_mbr.m_pad = rdwr_struct->m_sizeof;

#if	1
	{
		aclspv_id_t id_mdcr;
		aclty_t* ae2f_restrict mdcr;

		ae2f_ifezerr(mdcr = aclty_cfg_struct_mdcr(mbr
				, mbr->m_info.m_struct_mbr.m_pad.m_id
				? SpvDecorationOffsetIdEXT
				: SpvDecorationOffset
				, h_ctx
				)) return 0;

		id_mdcr = mdcr->m_type_id;

		rdwr_struct = &__get_type_uniques(h_ctx)[pad];
		ae2f_ifezerr(mbr = aclty_find(id_mbr, h_ctx))
			return 0;
		ae2f_ifezerr(mdcr = aclty_find(id_mdcr, h_ctx))
			return 0;

		mdcr->m_info.m_dcr.m_num_oprnd = 1;
		mdcr->m_info.m_dcr.m_oprnd[0] = mbr->m_info.m_struct_mbr.m_pad.m_id 
			? mbr->m_info.m_struct_mbr.m_pad.m_id
			: mbr->m_info.m_struct_mbr.m_pad.m_lit.m_wrd;

		dbg_prefix(a);
		dbg_call(fprintf, (stderr, "struct %u pad calculation (std430): %u %u\n"
					, (unsigned)rdwr_struct->m_type_id
					, (unsigned)mdcr->m_info.m_dcr.m_op
					, (unsigned)mdcr->m_info.m_dcr.m_oprnd[0]
					));
	}
#endif

	{
		const aclconst_specsz sz = rdwr_struct->m_sizeof;
		aclconst_specsz add;

#define	__ADD(r, c_x, c_y)								\
		{									\
			(r).m_id = 0;							\
			(r).m_lit.m_max = (c_x).m_lit.m_max + (c_y).m_lit.m_max;	\
		}

		_aclconst_specsize_op2(L
				, add
				, new_sz
				, sz
				, SpvOpIAdd
				, __ADD
				, h_ctx);

		rdwr_struct = &__get_type_uniques(h_ctx)[pad];
		rdwr_struct->m_sizeof = add;

		dbg_prefix(a);
		dbg_call(fprintf, (stderr, "struct %u pad recalculated(std430): %u %u\n"
					, (unsigned)rdwr_struct->m_type_id
					, (unsigned)rdwr_struct->m_sizeof.m_id
					, (unsigned)rdwr_struct->m_sizeof.m_lit.m_wrd
					));

#undef	__ADD
	}

	{
		const aclconst_specsz sz = rdwr_struct->m_sizeof;
		const aclspv_wrd_t algn = rdwr_struct->m_alignof;
		aclconst_specsz fin;

		fin = aclconst_alignup1(sz, algn, h_ctx);
		rdwr_struct = &__get_type_uniques(h_ctx)[pad];
		rdwr_struct->m_sizeof = fin;
	}

	ae2f_ifezerr(mbr = aclty_find(id_mbr, h_ctx))
		return 0;

	return mbr;
}
#endif

/** @see aclty_add_struct_mbr_std140 in ./mbr.h — the STD140 rules: the
 * offset is the aligned size so far, and a struct | array | matrix member is
 * aligned to 16 while a scalar or vector keeps its own alignment (`vec2` stays
 * an 8-byte slot, `vec3` is already a 16-byte one). the member type itself is
 * never rewritten: its alignment belongs to the type, not to this layout.
 * this is also where an OPAQUE member poisons the struct: a type with no
 * memory layout cannot sit in one. */
aclty_t* aclty_add_struct_mbr_std140(
		aclty_t* ae2f_restrict rdwr_struct,
		aclspv_id_t c_id,
		const aclspv_bool_t c_row,
		h_aclspv_ctx_t h_ctx) {
	aclty_t* ae2f_restrict mbr;
	aclspv_wrd_t pad = (aclspv_wrd_t)(rdwr_struct - __get_type_uniques(h_ctx));

	aclspv_wrd_t new_algn = aclty_getalign(c_id, h_ctx);
	aclconst_specsz new_sz = aclty_getsize(c_id, h_ctx);
	aclspv_id_t id_mbr;

	/** an opaque resource handle or descriptor array cannot sit in a struct. */
	if(s_is_opaque_member(c_id, h_ctx)) {
		err_puts("an opaque resource cannot be a struct member");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 0;
	}

	/** an opaque member poisons the struct: a type with no memory layout
	 * cannot sit in one. */
	if(aclty_is_nopod(c_id, h_ctx)) {
		ae2f_ifnezerr_strict(rdwr_struct->m_field0 >> ACLTY_FIELD0_OFF_NOPOD & 1) {
			err_puts("it is already not pod.");
			return 0;
		}

		rdwr_struct->m_field0 |= ACLTY_FIELD0_NOPOD;
	}

	/** every call that mints a type or a constant may GROW the arena and move
	 * every node. an `aclty_t*` is a BORROWED view: after such a call the node
	 * is taken again from `pad` (the struct) or from `id_mbr` (the member). */
	{
		const aclspv_wrd_t c_mbr_algn = s_std140_mbr_align(c_id, new_algn, h_ctx);

		rdwr_struct->m_alignof = rdwr_struct->m_alignof < c_mbr_algn
			? c_mbr_algn
			: rdwr_struct->m_alignof;
	}

	{
		aclconst_specsz sz;

		sz = aclconst_alignup1(rdwr_struct->m_sizeof, rdwr_struct->m_alignof, h_ctx);
		rdwr_struct = &__get_type_uniques(h_ctx)[pad];
		rdwr_struct->m_sizeof = sz;
	}

	{
		const aclspv_id_t	C_ID_STRUCT = rdwr_struct->m_type_id;
		const aclspv_wrd_t	C_IDX
			= (aclspv_wrd_t)(rdwr_struct->m_info.m_struct.m_num_mbr);

		ae2f_ifezerr(mbr = aclty_struct_add_mbr(rdwr_struct, c_id, h_ctx))
			return 0;

		/** the member is a node in the SAME arena: keep its id, not the
		 * pointer, across the matrix decoration below. */
		id_mbr = mbr->m_type_id;

		ae2f_ifezerr(s_cfg_mbr_mat(C_ID_STRUCT, C_IDX, c_id, c_row, h_ctx))
			return 0;
	}

	rdwr_struct = &__get_type_uniques(h_ctx)[pad];
	ae2f_ifezerr(mbr = aclty_find(id_mbr, h_ctx))
		return 0;

	mbr->m_info.m_struct_mbr.m_pad = rdwr_struct->m_sizeof;

#if	1
	{
		aclspv_id_t id_mdcr;
		aclty_t* ae2f_restrict mdcr;

		ae2f_ifezerr(mdcr = aclty_cfg_struct_mdcr(mbr
				, mbr->m_info.m_struct_mbr.m_pad.m_id
				? SpvDecorationOffsetIdEXT
				: SpvDecorationOffset
				, h_ctx
				)) return 0;

		id_mdcr = mdcr->m_type_id;

		rdwr_struct = &__get_type_uniques(h_ctx)[pad];
		ae2f_ifezerr(mbr = aclty_find(id_mbr, h_ctx))
			return 0;
		ae2f_ifezerr(mdcr = aclty_find(id_mdcr, h_ctx))
			return 0;

		mdcr->m_info.m_dcr.m_num_oprnd = 1;
		mdcr->m_info.m_dcr.m_oprnd[0] = mbr->m_info.m_struct_mbr.m_pad.m_id 
			? mbr->m_info.m_struct_mbr.m_pad.m_id
			: mbr->m_info.m_struct_mbr.m_pad.m_lit.m_wrd;

		dbg_prefix(a);
		dbg_call(fprintf, (stderr, "struct %u pad calculation (std140): %u %u\n"
					, (unsigned)rdwr_struct->m_type_id
					, (unsigned)mdcr->m_info.m_dcr.m_op
					, (unsigned)mdcr->m_info.m_dcr.m_oprnd[0]
					));
	}
#endif

	{
		const aclconst_specsz sz = rdwr_struct->m_sizeof;
		aclconst_specsz add;

#define	__ADD(r, c_x, c_y)								\
		{									\
			(r).m_id = 0;							\
			(r).m_lit.m_max = (c_x).m_lit.m_max + (c_y).m_lit.m_max;	\
		}

		_aclconst_specsize_op2(L
				, add
				, new_sz
				, sz
				, SpvOpIAdd
				, __ADD
				, h_ctx);

		rdwr_struct = &__get_type_uniques(h_ctx)[pad];
		rdwr_struct->m_sizeof = add;

		dbg_prefix(a);
		dbg_call(fprintf, (stderr, "struct %u pad recalculated (std140): %u %u\n"
					, (unsigned)rdwr_struct->m_type_id
					, (unsigned)rdwr_struct->m_sizeof.m_id
					, (unsigned)rdwr_struct->m_sizeof.m_lit.m_wrd
					));

#undef	__ADD
	}

	{
		const aclconst_specsz sz = rdwr_struct->m_sizeof;
		const aclspv_wrd_t algn = rdwr_struct->m_alignof;
		aclconst_specsz fin;

		fin = aclconst_alignup1(sz, algn, h_ctx);
		rdwr_struct = &__get_type_uniques(h_ctx)[pad];
		rdwr_struct->m_sizeof = fin;
	}

	ae2f_ifezerr(mbr = aclty_find(id_mbr, h_ctx))
		return 0;

	return mbr;
}

/** non-grow (union) */
aclty_t* aclty_add_struct_mbr_un(
		aclty_t* ae2f_restrict rdwr_struct,
		aclspv_id_t c_id,
		ae2f_unused const aclspv_bool_t c_row,
		h_aclspv_ctx_t h_ctx) {
	aclspv_wrd_t new_algn = aclty_getalign(c_id, h_ctx);
	aclconst_specsz new_sz = (aclty_getsize(c_id, h_ctx));
	aclspv_wrd_t pad = (aclspv_wrd_t)(rdwr_struct - __get_type_uniques(h_ctx));

	if(s_is_opaque_member(c_id, h_ctx)) {
		err_puts("an opaque resource cannot be a struct member");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 0;
	}

	/** an opaque member poisons the struct: a type with no memory layout
	 * cannot sit in one. (mirrors aclty_add_struct_mbr_std430) */
	if(aclty_is_nopod(c_id, h_ctx)) {
		ae2f_ifnezerr_strict(rdwr_struct->m_field0 >> ACLTY_FIELD0_OFF_NOPOD & 1) {
			err_puts("it is already not pod.");
			return 0;
		}

		rdwr_struct->m_field0 |= ACLTY_FIELD0_NOPOD;
	}

	rdwr_struct->m_alignof = rdwr_struct->m_alignof < new_algn ? new_algn : rdwr_struct->m_alignof;

	{
		const aclconst_specsz sz = rdwr_struct->m_sizeof;
		aclconst_specsz cnd, gt;

#define	__GT(r, c_x, c_y)								\
		{									\
			(r).m_id = 0;							\
			(r).m_lit.m_max = (c_x).m_lit.m_max > (c_y).m_lit.m_max;	\
		}

		_aclconst_specsize_op2_bool(L
				, cnd
				, new_sz
				, sz
				, SpvOpUGreaterThan
				, __GT
				, h_ctx);

		_aclconst_specsize_op3_sel(L
				, gt
				, cnd
				, new_sz
				, sz
				, h_ctx
				);

		rdwr_struct = &__get_type_uniques(h_ctx)[pad];
		rdwr_struct->m_sizeof = gt;

		dbg_prefix(a);
		dbg_call(fprintf, (stderr, "struct %u pad recalculated (un): %u %u\n"
					, (unsigned)rdwr_struct->m_type_id
					, (unsigned)rdwr_struct->m_sizeof.m_id
					, (unsigned)rdwr_struct->m_sizeof.m_lit.m_wrd
					));

#undef	__GT
	}

	{
		const aclconst_specsz sz = rdwr_struct->m_sizeof;
		const aclspv_wrd_t algn = rdwr_struct->m_alignof;
		aclconst_specsz fin;

		fin = aclconst_alignup1(sz, algn, h_ctx);
		rdwr_struct = &__get_type_uniques(h_ctx)[pad];
		rdwr_struct->m_sizeof = fin;
	}

	{
		typedef aclty_t* ae2f_restrict pcxtp_t;
		pcxtp_t mbr, mbr_offset;
		aclspv_id_t id_mbr;

		ae2f_ifezerr(mbr = aclty_struct_add_mbr(rdwr_struct, c_id, h_ctx))
			return 0;

#define	rdwr_struct

		mbr->m_info.m_struct_mbr.m_pad.m_id = 0;
		mbr->m_info.m_struct_mbr.m_pad.m_lit.m_max = 0;

		id_mbr = mbr->m_type_id;

#if	1
		ae2f_ifezerr(mbr_offset = aclty_cfg_struct_mdcr(mbr, SpvDecorationOffset, h_ctx))
			return 0;

		mbr_offset->m_info.m_dcr.m_num_oprnd = 1;
		mbr_offset->m_info.m_dcr.m_oprnd[0] = 0x0;
#endif

#undef	rdwr_struct

		ae2f_ifezerr(mbr = aclty_find(id_mbr, h_ctx))
			return 0;

		return mbr;
	}
}
