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


#include "./aclty.h"
#include <ae2f/pat/dbg.h>

ae2f_ccpure	aclty_t* aclty_find(const aclspv_id_t c, const h_aclspv_ctx_t h_ctx) {
	ae2fpat_assertassume_strict(h_ctx);

	ae2f_ifneznrm(c) {
		size_t	C = (size_t)h_ctx->m_num_type_uniques;
		aclty_t* ae2f_restrict P =  (aclty_t* ae2f_restrict)h_ctx->m_type_uniques.m_p;
		while( C --> 0 && (P++)->m_id != c) {}
		return ae2f_expected_strict(
				(C) < (size_t)(h_ctx->m_num_type_uniques)
				) ? P - 1 : 0;
	}

	return 0;
}

ae2f_ccpure	aclty_t* aclty_find_by_type_id(const aclty_id_t c, const h_aclspv_ctx_t h_ctx) {
	ae2fpat_assertassume_strict(h_ctx);

	ae2f_ifneznrm(c) {
		size_t	C = (size_t)h_ctx->m_num_type_uniques;
		aclty_t* ae2f_restrict P =  (aclty_t* ae2f_restrict)h_ctx->m_type_uniques.m_p;
		while( C --> 0 && (P++)->m_type_id != c) {}
		return ae2f_expected_strict(
				(C) < (size_t)(h_ctx->m_num_type_uniques)
				) ? P - 1 : 0;
	}

	return 0;
}

ae2f_ccpure	aclty_id_t aclty_type_id(const aclspv_id_t c, const h_aclspv_ctx_t h_ctx) {
	ae2f_ifneznrm_strict(c >= ACLSPV_ID_END) {
		const aclty_t* ae2f_restrict p = aclty_find(c, h_ctx);
		return p ? p->m_type_id : 0;
	}

	/** the OpenCL environment has no signedness on OpTypeInt: the signed and
	 * unsigned widths share the unsigned type declaration. the semantic id
	 * stays signed for instruction selection. */
	if(h_ctx && h_ctx->m_usrcfg.m_mdl_mem == (aclspv_wrd_t)SpvMemoryModelOpenCL) {
		switch(c) {
			case ACLSPV_ID_I8:	return ACLSPV_ID_U8;
			case ACLSPV_ID_I16:	return ACLSPV_ID_U16;
			case ACLSPV_ID_I32:	return ACLSPV_ID_U32;
			case ACLSPV_ID_I64:	return ACLSPV_ID_U64;

			case ACLSPV_ID_U8:
			case ACLSPV_ID_U16:
			case ACLSPV_ID_U32:
			case ACLSPV_ID_U64:
			case ACLSPV_ID_BOOL:
			case ACLSPV_ID_VOID:
			default:
				break;
		}
	}

	return c;
}

/** two non-aggregate type nodes whose EMITTED declaration is identical. the
 * semantic nodes stay distinct (signedness and the C spelling live in
 * `m_id`), but the module may carry only one result id for the declaration. */
static ae2f_ccpure aclspv_bool_t s_emitted_eq(
		const aclty_t* ae2f_restrict A,
		const aclty_t* ae2f_restrict B,
		const h_aclspv_ctx_t h_ctx
		) {
	if(A->m_class != B->m_class)
		return 0;

	switch(A->m_class) {
		case ACLTY_VEC:
			return (aclspv_bool_t)(
					A->m_info.m_vec.m_num == B->m_info.m_vec.m_num
					&& aclty_type_id(A->m_info.m_vec.m_type, h_ctx)
						== aclty_type_id(B->m_info.m_vec.m_type, h_ctx));

		case ACLTY_MAT:
			return (aclspv_bool_t)(
					A->m_info.m_mat.m_num_rows == B->m_info.m_mat.m_num_rows
					&& A->m_info.m_mat.m_num_cols == B->m_info.m_mat.m_num_cols
					&& A->m_info.m_mat.m_coop == B->m_info.m_mat.m_coop
					&& A->m_info.m_mat.m_coop_scope == B->m_info.m_mat.m_coop_scope
					&& A->m_info.m_mat.m_coop_use == B->m_info.m_mat.m_coop_use
					&& A->m_info.m_mat.m_coop_scope_spec == B->m_info.m_mat.m_coop_scope_spec
					&& A->m_info.m_mat.m_coop_use_spec == B->m_info.m_mat.m_coop_use_spec
					&& aclty_type_id(A->m_info.m_mat.m_type, h_ctx)
						== aclty_type_id(B->m_info.m_mat.m_type, h_ctx));

		case ACLTY_IMG:
			return (aclspv_bool_t)(
					A->m_info.m_img.m_dim == B->m_info.m_img.m_dim
					&& A->m_info.m_img.m_depth == B->m_info.m_img.m_depth
					&& A->m_info.m_img.m_arrayed == B->m_info.m_img.m_arrayed
					&& A->m_info.m_img.m_ms == B->m_info.m_img.m_ms
					&& A->m_info.m_img.m_sampled == B->m_info.m_img.m_sampled
					&& A->m_info.m_img.m_format == B->m_info.m_img.m_format
					&& A->m_info.m_img.m_access == B->m_info.m_img.m_access
					&& aclty_type_id(A->m_info.m_img.m_sampled_type, h_ctx)
						== aclty_type_id(B->m_info.m_img.m_sampled_type, h_ctx));

		case ACLTY_IMG_CL:
			return (aclspv_bool_t)(
					A->m_info.m_img_cl.m_dim == B->m_info.m_img_cl.m_dim
					&& A->m_info.m_img_cl.m_depth == B->m_info.m_img_cl.m_depth
					&& A->m_info.m_img_cl.m_arrayed == B->m_info.m_img_cl.m_arrayed
					&& A->m_info.m_img_cl.m_ms == B->m_info.m_img_cl.m_ms
					&& A->m_info.m_img_cl.m_access == B->m_info.m_img_cl.m_access
					&& aclty_type_id(A->m_info.m_img_cl.m_sampled_type, h_ctx)
						== aclty_type_id(B->m_info.m_img_cl.m_sampled_type, h_ctx));

		case ACLTY_SAMPLED_IMG:
			return (aclspv_bool_t)(
					A->m_info.m_sampled_img.m_vme == B->m_info.m_sampled_img.m_vme
					&& aclty_type_id(A->m_info.m_sampled_img.m_img, h_ctx)
						== aclty_type_id(B->m_info.m_sampled_img.m_img, h_ctx));

		case ACLTY_UNTYPED_PTR:
			return (aclspv_bool_t)(
					A->m_info.m_untyped_ptr.m_storage
					== B->m_info.m_untyped_ptr.m_storage);

		case ACLTY_SAMPLER:
		case ACLTY_NBAR:
		case ACLTY_EVENT:
		case ACLTY_ACCEL:
			return 1;

		/** pointers and the real aggregates may be declared more than once;
		 * the function type is compared after its arguments are attached. */
		case ACLTY_FN:
		case ACLTY_FN_ARG:
		case ACLTY_ARR:
		case ACLTY_PTR:
		case ACLTY_STRUCT:
		case ACLTY_STRUCT_MBR:
		case ACLTY_DCR:
		case ACLTY_RESERVED:
		default:
			return 0;
	}
}

aclspv_id_t aclty_emitted_dup(
		const aclty_t* ae2f_restrict rd_tar,
		aclspv_wrdcount_t c_skip,
		const h_aclspv_ctx_t h_ctx
		) {
	aclspv_wrdcount_t i = h_ctx->m_num_type_uniques;

	while(i --> 0) {
		const aclty_t* ae2f_restrict P
			= &((const aclty_t*)h_ctx->m_type_uniques.m_p)[i];

		unless(i == c_skip || P->m_class == ACLTY_RESERVED) {
			if(s_emitted_eq(rd_tar, P, h_ctx))
				return P->m_type_id;
		}
	}

	return 0;
}

aclconst_specsz	aclty_getsize(const aclspv_id_t c, const h_aclspv_ctx_t h_ctx) {
	aclconst_specsz	r = {0, };
	ae2f_ifneznrm_strict(c >= ACLSPV_ID_END) {
		aclty_t* ae2f_restrict cxtp = aclty_find(c, h_ctx);
		ae2f_ifezerr(cxtp) {
			aclconst_specsz_set_wrd(&r, 0);
			return r;
		}

		/** abstract shit */
		return cxtp->m_sizeof;
	}

	{
		aclconst_specsz_set_wrd(&r, (aclty_get_sclr_width(c) + 7) >> 3);
		return r;
	}
}

ae2f_ccpure	aclspv_wrd_t	aclty_getalign(const aclspv_id_t c, const h_aclspv_ctx_t h_ctx) {
	ae2f_ifneznrm_strict(c >= ACLSPV_ID_END) {
		aclty_t* ae2f_restrict cxtp	= aclty_find(c, h_ctx);
		ae2f_ifezerr(cxtp)			return 0;
		return cxtp->m_alignof;
	}

	return (aclty_get_sclr_width(c) + 7) >> 3;
}

ae2f_ccpure	aclspv_bool_t	aclty_is_nopod(
		const aclty_id_t	c,
		const h_aclspv_ctx_t	h_ctx
		) {
	aclty_t* ae2f_restrict p;

	/** a builtin id has no type node and is never opaque. */
	if(!c || c < ACLSPV_ID_END)
		return 0;

	p = aclty_find(c, h_ctx);

	return p
		? (aclspv_bool_t)((p->m_field0 & ACLTY_FIELD0_NOPOD) != 0)
		: 0;
}
