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
 * See the LICENSE file, including LLVM Exceptions.
 */

/** @file aclcur/ra/alias.c
 * the DESCRIPTOR ALIAS a vectorised loop needs, and why it is legal.
 *
 * THE PROBLEM. under Logical addressing a pointer is abstract: `OpBitcast` may
 * not have a pointer operand at all (spirv-val: "Instruction may not have a
 * logical pointer operand"), and an `OpAccessChain` result type must agree with
 * indexing into its base's pointee. so a `vec<N>` load out of a `T[]` buffer is
 * simply not expressible — the ARRAY itself has to be `vec<N>[]`.
 *
 * THE MECHANISM. declare ONE MORE `OpVariable` at the SAME DescriptorSet /
 * Binding, typed `struct { vec<N>[] }` with ArrayStride N*sizeof(T). the two
 * descriptors address one storage with different block layouts.
 *
 * WHY VULKAN ALLOWS IT, in its own words:
 *
 *   "There are no limits on the number of shader variables that can have
 *    overlapping set and binding values in a shader"
 *
 *   "it is valid for multiple descriptor arrays in a shader to use the same set
 *    and binding number, as long as they are all compatible with the descriptor
 *    type in the pipeline layout. This means ... an array of buffer descriptors
 *    can be used with multiple different block layouts."
 *
 * an alias and its original are both VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, so they
 * are compatible; only the block layout differs, which is the case the spec
 * names outright.
 *
 * WHAT IS NOT CHANGED. the original type is never mutated: its array, its
 * ArrayStride, its struct and the declared entry-point argument stay exactly as
 * the frontend built them. the widening only ever ADDS a type and a variable.
 *
 * WHAT IS REFUSED. an object with no recorded binding, or one that is not
 * StorageBuffer, gets no alias — the pass then leaves that loop scalar rather
 * than emit a descriptor the spec's guarantee does not cover.
 *
 * NO `Aliased` DECORATION. the spec says hazards "should" be guarded by one, not
 * "must" — and there is no hazard here: the vectorised loop uses ONLY the alias
 * for the widened object, and the scalar code outside it uses only the
 * original. they never both write.
 * */

#include "./loopvec_i.h"

#include <aclty.h>
#include <aclutil/emitx.h>
#include <aclmem.h>

#include <stdio.h>

/** the emitted "accepts a storage-buffer POINTER" type for `vec<N>[]`, or 0.
 *
 * the alias's array carries ArrayStride N*sizeof(T), which is what makes lane
 * k of vector i land on element i*N+k of the original — the two layouts describe
 * the same bytes. */
static aclspv_id_t s_alias_ty(
		aclspv_id_t	c_vec_ty,
		aclspv_wrd_t	c_width,
		aclspv_id_t	c_elm_ty,
		aclspv_id_t* ae2f_restrict	wr_arr_ty,
		h_aclspv_ctx_t	h_ctx) {
	aclconst_specsz	cnt;
	aclconst_specsz	elm_sz;
	aclspv_id_t	c_arr;

	elm_sz = aclty_getsize(c_elm_ty, h_ctx);

	if(elm_sz.m_id)
		return 0;

	/** count 0 spells the runtime array; the alignment argument is the vector
	 * element's own, which the stride rounds up to. */
	aclconst_specsz_set_wrd(&cnt, 0);

	c_arr = aclty_mk_arr3(
			c_vec_ty
			, cnt
			, elm_sz.m_lit.m_wrd * c_width
			, h_ctx);

	unless(c_arr)
		return 0;

	/** the ARRAY id, which the caller's outer chain must name exactly. */
	if(wr_arr_ty)
		*wr_arr_ty = c_arr;

	/** a StorageBuffer variable must be typed as a STRUCT (or an array of one),
	 * never a bare runtime array — spirv-val: "StorageBuffer OpVariable has
	 * illegal type ... must be typed as OpTypeStruct, or an array of this
	 * type". the alias gets the same single-member Block wrapper the frontend
	 * puts on a buffer argument. */
	return aclty_mk_struct_single_blk(
			c_arr
			, (aclty_struct_field0_t)ACLTY_STRUCT_FIELD0_BLOCK
			, 0
			, h_ctx);
}

/** mint the alias variable for object c_box and decorate it with the same
 * DescriptorSet / Binding its original carries.
 *
 * @return the alias's OpVariable result id, or 0 when the object cannot be
 * aliased (no recorded binding, wrong storage class, or an allocation failure).
 * a 0 return leaves the caller to keep the loop scalar. */
aclspv_id_t	aclcur_vec_alias_mint(
		aclcur_idx_t	c_box,
		aclspv_id_t	c_vec_ty,
		aclspv_wrd_t	c_width,
		aclspv_id_t	c_elm_ty,
		aclspv_id_t* ae2f_restrict	wr_arr_ty,
		h_aclspv_ctx_t	h_ctx) {
	const aclcur_box_t* p_box;
	aclspv_id_t c_arr;
	aclspv_id_t c_ptr;
	aclspv_id_t c_var;

	ae2f_ifezerr(h_ctx)
		return 0;

	p_box = aclcur_box_at(c_box, h_ctx);

	ae2f_ifezerr(p_box)
		return 0;

	/** only a BOUND storage buffer has a descriptor to alias. anything else
	 * keeps its scalar form, which is the safe degradation. */


	if(p_box->m_bind_set == ACLCUR_BOX_BIND_NONE
			|| p_box->m_bind_idx == ACLCUR_BOX_BIND_NONE)
		return 0;

	if(p_box->m_storage_class != (aclspv_wrd_t)SpvStorageClassStorageBuffer)
		return 0;

	c_arr = s_alias_ty(c_vec_ty, c_width, c_elm_ty, wr_arr_ty, h_ctx);

	unless(c_arr)
		return 0;


	ae2f_ifezerr(c_ptr = aclty_mk_ptr(
				c_arr
				, (enum SpvStorageClass_)p_box->m_storage_class
				, h_ctx))
		return 0;



	c_var = aclctx_newid(h_ctx);

	/** aclutil_emitx_* returns the NEW word count, and 0 on failure, so the
	 * test is "if the count came back zero". */
	ae2f_ifezerr(h_ctx->m_count.m_vars = aclutil_emitx_4(
				&h_ctx->m_section.m_vars
				, h_ctx->m_count.m_vars
				, SpvOpVariable
				, c_ptr
				, c_var
				, p_box->m_storage_class))
		return 0;

	/** the SAME coordinate: this is the whole point, and the spec's guarantee
	 * is stated in exactly these terms (see the file comment). */
	ae2f_ifezerr(h_ctx->m_count.m_decorate = aclutil_emitx_4(
				&h_ctx->m_section.m_decorate
				, h_ctx->m_count.m_decorate
				, SpvOpDecorate
				, c_var
				, SpvDecorationDescriptorSet
				, p_box->m_bind_set))
		return 0;

	ae2f_ifezerr(h_ctx->m_count.m_decorate = aclutil_emitx_4(
				&h_ctx->m_section.m_decorate
				, h_ctx->m_count.m_decorate
				, SpvOpDecorate
				, c_var
				, SpvDecorationBinding
				, p_box->m_bind_idx))
		return 0;


	/** LIST IT IN THE ENTRY POINT. from spir-v 1.4 every global the entry point
	 * uses is named in its OpEntryPoint interface, and spirv-val rejects a
	 * listed variable the interface omits ("used by entry point ... but is not
	 * listed as an interface"). the alias is minted after the arguments were
	 * listed, so it appends itself and bumps the operand count. */
	unless(p_box->m_idx_entp_cnt == ACLCUR_BOX_BIND_NONE) {
		ae2f_ifnezerr_strict(s_aclmem_cgrow2(
					&h_ctx->m_section.m_entp
					, h_ctx->m_count.m_entp + 1u
					, sizeof(aclspv_wrd_t)
					, ACLSPV_COMPILE_ALLOC_FAILED))
			return 0;

		((aclspv_wrd_t*)h_ctx->m_section.m_entp.m_p)[h_ctx->m_count.m_entp++]
			= c_var;

		((aclspv_wrd_t*)h_ctx->m_section.m_entp.m_p)[p_box->m_idx_entp_cnt]
			+= 0x10000u;
	}

	return c_var;
}
