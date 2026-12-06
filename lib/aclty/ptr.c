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

#include "./ptr.h"
#include "./implutil.h"
#include "../aclty.h"

#include <aclutil/emitx.h>

#include <aclctx/capability.h>
#include <aclctx/extension.h>
#include <aclcfg/ptr.h>

#include <aclmem.h>

#include <ae2f/cc/pause.h>

/** 1 when same */
ae2f_inline_f ae2f_ccpure static aclspv_bool_t s_ndeq(
		const aclty_t* const ae2f_restrict A,
		const aclty_t* const ae2f_restrict B
		)
{
	if(B->m_class != ACLTY_PTR) return 0;

	if(B->m_info.m_ptr.m_storage != A->m_info.m_ptr.m_storage)
		return 0;

	if(B->m_info.m_ptr.m_type != A->m_info.m_ptr.m_type)
		return 0;

	return 1;
}

ae2f_inline_f ae2f_ccpure static aclspv_wrdcount_t s_find_node(
		const aclty_t* const ae2f_restrict rd_tar,
		const h_aclspv_ctx_t			h_ctx
		) {
	aclspv_wrdcount_t IDX = (h_ctx)->m_num_type_uniques;
	ae2f_ifezerr(h_ctx->m_type_uniques.m_p)
		return 0xFFFFFFFF;

	ae2f_ifnezerr((h_ctx)->m_num_type_uniques > (aclspv_wrd_t)(h_ctx->m_type_uniques.m_sz / sizeof(aclty_t)))
		return 0xFFFFFFFF;

	while(IDX-- 
			&& !s_ndeq(
				rd_tar
				, ((const aclty_t* ae2f_restrict)h_ctx->m_type_uniques.m_p) + IDX))
	{ ae2fcc_pause(); }

	return IDX;
}

ae2f_inline_f static struct __ret s_ret(const h_aclspv_ctx_t h_ctx, const aclty_t* ae2f_restrict rd_cxtp)
{
	aclspv_wrdcount_t	IDX = s_find_node(rd_cxtp, h_ctx);

	ae2f_ifezerr_strict(IDX == 0xFFFFFFFF) {
		struct	__ret		RET;
		RET.m_id	= __get_type_uniques(h_ctx)[IDX].m_id;
		RET.m_isfirst	= 0;
		return RET;
	}

	return s_ret_new(h_ctx, rd_cxtp, 0, 1);
}

#include "../aclty.h"

aclspv_id_t aclty_mk_ptr(
		const aclspv_id_t	c_type_elm,
		const SpvStorageClass	c_storage_class,
		const h_aclspv_ctx_t	h_ctx
		)
{
	aclty_t		TAR;


	aclmemzero(&TAR, sizeof(TAR));

	TAR.m_class			= ACLTY_PTR;
	TAR.m_info.m_ptr.m_type		= c_type_elm;
	TAR.m_info.m_ptr.m_storage	= c_storage_class;
	TAR.m_alignof			= s_aclcfg_get_ptrsz(h_ctx);

	TAR.m_sizeof.m_id = 0;
	aclconst_specsz_set_wrd(&TAR.m_sizeof, TAR.m_alignof);

	unless(s_aclcfg_get_ptrsz(h_ctx)) {
		TAR.m_field0 |= ACLTY_FIELD0_NOPOD;
	}

	switch((aclspv_wrd_t)c_storage_class) {
		/** input|output's element type should not be a structure */
		case SpvStorageClassInput:
		case SpvStorageClassOutput:
			{
				aclty_t* ae2f_restrict p_elm = aclty_find(c_type_elm, h_ctx);
				ae2f_ifnezerr_strict(p_elm && p_elm->m_class == ACLTY_STRUCT) {
					err_puts("struct on input|output buffer is illegal.\n");
					return 0;
				}
			}

			break;

		default:
			break;
	}

	{
		const struct __ret ID = s_ret(h_ctx, &TAR); 
		ae2f_ifezerr(ID.m_id)	return 0;
		unless(ID.m_isfirst)	return ID.m_id;

		ae2f_ifezerr(h_ctx->m_count.m_types = aclutil_emitx_4(
					&h_ctx->m_section.m_types
					, h_ctx->m_count.m_types
					, SpvOpTypePointer
					, ID.m_id
					, (aclspv_wrd_t) c_storage_class
					, aclty_type_id(c_type_elm, h_ctx)
					)) return 0;

		/** a PHYSICAL pointer carries the step of ONE element: `p[i]` is
		 * `OpPtrAccessChain`, and that instruction scales its operand by the
		 * `ArrayStride` of the BASE POINTER's type. the step is derived, never
		 * spelled — it is the pointee's own size under the declaration's
		 * layout, the same number an array of that type would use — so a
		 * pointer type has exactly one, and no two declarations can disagree
		 * about it.
		 *
		 * an AGGREGATE pointee is left alone: `p[i]` into a struct or an array
		 * indexes the pointee (`OpAccessChain`), it does not step the pointer.
		 * an opaque one (a cooperative matrix) has no size to step by.
		 *
		 * a DEFAULT scalar pointee (`i32`, `f32`, ...) has no type NODE — its
		 * id is its type — so a null `p_elm` is the plain, steppable case, and
		 * `aclty_getsize` answers for it anyway. */
		if(s_aclcfg_get_ptrsz(h_ctx)
				&& c_storage_class != SpvStorageClassImage
				&& c_storage_class != SpvStorageClassInput
				&& c_storage_class != SpvStorageClassOutput) {
			/** every pointee with a known size carries the step: `p[i]` into
			 * an AGGREGATE indexes the pointee and never reads it, but
			 * `p + 1` on a pointer to a struct or an array is a step by that
			 * aggregate's own size, and `OpPtrAccessChain` scales by exactly
			 * this decoration. */
			const aclconst_specsz		SZ
				= aclty_getsize(c_type_elm, h_ctx);

			unless(!SZ.m_id) {
				/** a size that only specialization knows names no stride. */
			} else if(SZ.m_lit.m_wrd) {
				ae2f_ifezerr(h_ctx->m_count.m_decorate = aclutil_emitx_4(
							&h_ctx->m_section.m_decorate
							, h_ctx->m_count.m_decorate
							, SpvOpDecorate
							, ID.m_id
							, SpvDecorationArrayStride
							, SZ.m_lit.m_wrd
							)) return 0;
			}
		}

		return ID.m_id;
	}
}

aclspv_id_t aclty_mk_untyped_ptr(
		const SpvStorageClass	c_storage_class,
		CXCursor		c_cur,
		const h_aclspv_ctx_t	h_ctx
		) {
	aclty_t		TAR;
	aclspv_wrd_t	i;
	struct __ret	ID;

	/** untyped pointers dedup by storage class only: the data type is not
	 * part of OpTypeUntypedPointerKHR. */
	for(i = h_ctx->m_num_type_uniques; i --> 0;) {
		const aclty_t* const ae2f_restrict P
			= &__get_type_uniques(h_ctx)[i];

		if(P->m_class == ACLTY_UNTYPED_PTR
				&& P->m_info.m_untyped_ptr.m_storage == c_storage_class)
			return P->m_type_id;
	}

	aclmemzero(&TAR, sizeof(TAR));

	TAR.m_class			= ACLTY_UNTYPED_PTR;
	TAR.m_info.m_untyped_ptr.m_storage	= c_storage_class;
	TAR.m_alignof			= s_aclcfg_get_ptrsz(h_ctx);

	TAR.m_sizeof.m_id = 0;
	aclconst_specsz_set_wrd(&TAR.m_sizeof, TAR.m_alignof);

	unless(s_aclcfg_get_ptrsz(h_ctx))
		TAR.m_field0 |= ACLTY_FIELD0_NOPOD;

	ID = s_ret_new(h_ctx, &TAR, 0, 1);

	ae2f_ifezerr(ID.m_id)
		return 0;

	unless(ID.m_isfirst)
		return ID.m_id;

	/** OpTypeUntypedPointerKHR: [op|3][result id][storage class]. */
	ae2f_ifezerr(h_ctx->m_count.m_types = aclutil_emitx_3(
				&h_ctx->m_section.m_types
				, h_ctx->m_count.m_types
				, SpvOpTypeUntypedPointerKHR
				, ID.m_id
				, (aclspv_wrd_t)c_storage_class))
		return 0;

	ae2f_ifezerr(aclctx_add_extension_by_flag_cursor(
				h_ctx, "SPV_KHR_untyped_pointers", c_cur))
		return 0;

	if(c_storage_class == SpvStorageClassStorageBuffer) {
		ae2f_ifezerr(aclctx_add_extension_by_flag_cursor(
					h_ctx, "SPV_KHR_storage_buffer_storage_class"
					, c_cur))
			return 0;
	}

	ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
				h_ctx, SpvCapabilityUntypedPointersKHR, c_cur))
		return 0;

	return ID.m_id;
}
