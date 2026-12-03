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

#include "../aclty.h"
#include "./arr.h"
#include "./implutil.h"

#include <aclmem.h>
#include <aclexpr.h>
#include <aclctx/err.h>

#include <aclutil/emitx.h>
#include <aclctx/capability.h>
#include <aclctx/extension.h>

#include <ae2f/pat/dbg.h>

#include <.aclspv/const/spec.h>

/** a descriptor array has a COUNT but no byte layout: its element is an
 * opaque resource handle, so neither size nor stride can be derived. */
static aclspv_id_t s_mk_opaque_arr(
		const aclspv_id_t	c_type_elm,
		const aclconst_specsz	c_num_arr,
		h_aclspv_ctx_t		h_ctx
		) {
	aclty_t* ae2f_restrict arr;
	aclty_t* ae2f_restrict r;

	ae2f_ifezerr(arr = aclty_cfg_arr2(
				c_type_elm, c_num_arr, 0xFFFFFFFF, h_ctx))
		return 0;

	ae2f_ifezerr(r = aclty_build_arr(arr, h_ctx))
		return 0;

	return r->m_type_id;
}

aclspv_id_t aclty_mk_arr4(
		const aclspv_id_t	c_type_elm,
		const aclconst_specsz	c_num_arr,
		const aclspv_wrdcount_t	c_align,
		const aclspv_wrdcount_t	c_stride,
		const h_aclspv_ctx_t	h_ctx
		) {
	typedef aclty_t* ae2f_restrict p_cxtp_t;
	p_cxtp_t arr;
	aclty_t* ae2f_restrict r;

	/** a descriptor array has no stride to spell. */
	if(aclty_is_opaque_resource(c_type_elm, h_ctx))
		return s_mk_opaque_arr(c_type_elm, c_num_arr, h_ctx);

	/** no spelled stride: the layout's own rule decides. */
	if(c_stride == 0xFFFFFFFF)
		return aclty_mk_arr3(c_type_elm, c_num_arr, c_align, h_ctx);

	/** the step is part of the node from the start, so its size and its
	 * identity carry it — a decoration added afterwards would land on a node
	 * that was already interned for a different step. */
	ae2f_ifezerr(arr = aclty_cfg_arr2(c_type_elm, c_num_arr, c_stride, h_ctx)) {
		err_puts("aclutil_cfg_cxtp_arr has failed");
		return 0;
	}

	{
		const aclspv_id_t c_id_arr = arr->m_type_id;
		p_cxtp_t dcr = aclty_cfg_arr_dcr(
				arr
				, SpvDecorationArrayStride
				, h_ctx
				);

		ae2f_ifezerr(dcr)
			return 0;

		dcr->m_info.m_dcr.m_num_oprnd = 1;
		dcr->m_info.m_dcr.m_oprnd[0] = c_stride;

		ae2f_ifezerr(arr = aclty_find(c_id_arr, h_ctx))
			return 0;
	}

	r = aclty_build_arr(arr, h_ctx);

	ae2f_ifezerr(r) {
		err_puts("aclty_build_arr has failed\n");
		return 0;
	}

	return r->m_type_id;
}

aclspv_id_t aclty_mk_arr3(
		const aclspv_id_t	c_type_elm,
		const aclconst_specsz	c_num_arr,
		aclspv_wrdcount_t	c_stride,
		const h_aclspv_ctx_t	h_ctx
		) {
	typedef aclty_t* ae2f_restrict p_cxtp_t;
	p_cxtp_t arr;
	p_cxtp_t r;

	/** a descriptor array has no stride to spell. */
	if(aclty_is_opaque_resource(c_type_elm, h_ctx))
		return s_mk_opaque_arr(c_type_elm, c_num_arr, h_ctx);

	ae2f_ifezerr(arr = aclty_cfg_arr(c_type_elm, c_num_arr, h_ctx)) {
		err_puts("aclutil_cfg_cxtp_arr has failed");
		return 0;
	}

	if(c_stride != 0xFFFFFFFF) {
		/** appending the decoration may grow (and move) the type array:
		 * keep the array's id, not the pointer, across the call. */
		const aclspv_id_t c_id_arr = arr->m_type_id;
		p_cxtp_t arr_stride = aclty_cfg_arr_dcr(
				arr
				, SpvDecorationArrayStride
				, h_ctx
				);

		aclspv_wrd_t stride;
		aclconst_specsz elm_size = aclty_getsize(c_type_elm, h_ctx);

		ae2f_ifnezerr(elm_size.m_id) {
			err_puts("it has elm_size with id\n");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
			return 0;
		}

		stride = ae2f_expected_not_strict(elm_size.m_lit.m_max > (aclspv_wrdmax_t)0xFFFFFFFF)
			? 0
			: elm_size.m_lit.m_wrd;

		ae2f_ifezerr(stride) {
			return 0;
		}
		stride = (stride + c_stride - 1) & ~(c_stride - 1);

		arr_stride->m_info.m_dcr.m_num_oprnd = 1;
		arr_stride->m_info.m_dcr.m_oprnd[0] = stride;

		ae2f_ifezerr(arr = aclty_find(c_id_arr, h_ctx)) {
			return 0;
		}
	}

	r = aclty_build_arr(arr, h_ctx);
	ae2f_ifezerr(r) {
		err_puts("aclty_build_arr has failed\n");
		return 0;
	}

	ae2fpat_assertassume_strict(r->m_type_id);

	return r->m_type_id;
}

aclspv_id_t aclty_mk_arr2(
		const aclspv_id_t	c_type_elm,
		const aclspv_id_t	c_num_arr,
		const aclspv_wrdcount_t	c_decorate_stride,
		const h_aclspv_ctx_t	h_ctx
		) {
	aclconst_specsz num_arr;
	num_arr.m_id = c_num_arr;
	num_arr.m_lit.m_max = 0;

	return aclty_mk_arr3(
			c_type_elm
			, num_arr
			, c_decorate_stride
			, h_ctx
			);
}

#include <aclconst/align.h>
#include "./dcr.h"
#include "./dcr/util.h"

#if	1

static aclspv_bool_t s_is_same(
		const aclty_t* ae2f_restrict	rd0,
		const aclty_t* ae2f_restrict	rd1,
		h_aclspv_ctx_t				h_ctx
		) {
	if(rd0 == rd1) return 0;
	if(rd0->m_class != rd1->m_class) return 0;
	if(rd0->m_alignof != rd1->m_alignof) return 0;
	if(rd0->m_info.m_arr.m_type != rd1->m_info.m_arr.m_type) return 0;
	unless(aclconst_is_specsz_same(rd0->m_sizeof, rd1->m_sizeof, h_ctx))

	if(rd0->m_info.m_arr.m_num_dcr != rd1->m_info.m_arr.m_num_dcr)
		return 0;

	if(rd0->m_info.m_arr.m_num.m_id != rd1->m_info.m_arr.m_num.m_id)
		return 0;

	unless(rd0->m_info.m_arr.m_num_dcr)
		return 1;

	return aclty_is_dcr_same(
			&__get_type_uniques(h_ctx)[rd0->m_info.m_arr.m_dcr]
			, &__get_type_uniques(h_ctx)[rd1->m_info.m_arr.m_dcr]	
			, h_ctx
			);
}

static void s_free(aclty_t* ae2f_restrict fini, h_aclspv_ctx_t h_ctx) {
	if(fini->m_info.m_arr.m_dcr) {
		aclty_free_dcr(&__get_type_uniques(h_ctx)[fini->m_info.m_arr.m_dcr], h_ctx);
	}

	fini->m_class = ACLTY_RESERVED;
}

aclty_t* aclty_build_arr(
		aclty_t* ae2f_restrict	rdwr_arr,
		const h_aclspv_ctx_t		h_ctx
		) {
	aclspv_wrd_t	i = h_ctx->m_num_type_uniques;

	ae2f_ifezerr(rdwr_arr) return 0;
	ae2f_ifnezerr_strict(rdwr_arr->m_class != ACLTY_ARR)
		return 0;

	while(i --> 0) {
		aclty_t* cxtp2 = &__get_type_uniques(h_ctx)[i];
		if(s_is_same(rdwr_arr, cxtp2, h_ctx)) {
			/** failed */
			s_free(rdwr_arr, h_ctx);
			return cxtp2;
		}
	}

	if(!rdwr_arr->m_info.m_arr.m_num.m_id && rdwr_arr->m_info.m_arr.m_num.m_lit.m_max) {
		const aclspv_id_t SIZE_TY = aclty_get_sclr_uint(h_ctx->m_usrcfg.m_byte_size_type << 3);
		ae2f_ifezerr(SIZE_TY)	return 0;

		ae2f_ifezerr(rdwr_arr->m_info.m_arr.m_num.m_id = aclval_cfg_by_enum(
					rdwr_arr->m_info.m_arr.m_num.m_lit.m_max
					, h_ctx
					, (enum ACLSPV_ID_)SIZE_TY))
			return 0;
	} else {
		rdwr_arr->m_info.m_arr.m_num.m_lit.m_max = 0;
	}

	if(rdwr_arr->m_info.m_arr.m_num.m_id) {
		ae2f_ifezerr(h_ctx->m_count.m_types = aclutil_emitx_4(
					&h_ctx->m_section.m_types
					, h_ctx->m_count.m_types
					, SpvOpTypeArray
					, rdwr_arr->m_type_id
					, aclty_type_id(rdwr_arr->m_info.m_arr.m_type, h_ctx)
					, rdwr_arr->m_info.m_arr.m_num.m_id
					)) return 0;
	} else {
		/** a runtime array of opaque handles is a descriptor array: it needs
		 * the descriptor-indexing extension and RuntimeDescriptorArray. */
		if(aclty_is_opaque_resource(rdwr_arr->m_info.m_arr.m_type, h_ctx)) {
			ae2f_ifezerr(aclctx_add_extension_by_flag(
						h_ctx, "SPV_EXT_descriptor_indexing"))
				return 0;

			ae2f_ifezerr(aclctx_add_capability_by_flag(
						h_ctx, SpvCapabilityRuntimeDescriptorArray))
				return 0;
		} else {
#if	__ACLSPV_OpCapabilityShader
			ae2f_ifezerr(aclctx_add_capability_by_flag(
						h_ctx, SpvCapabilityShader)) {
				err_puts("SpvOpTypeRuntimeArray, SpvCapabilityShader");
				return 0;
			}
#else
			return 0;
#endif
		}

		ae2f_ifezerr(h_ctx->m_count.m_types = aclutil_emitx_3(
					&h_ctx->m_section.m_types
					, h_ctx->m_count.m_types
					, SpvOpTypeRuntimeArray
					, rdwr_arr->m_type_id
					, aclty_type_id(rdwr_arr->m_info.m_arr.m_type, h_ctx)
					)) return 0;

		rdwr_arr->m_field0 |= ACLTY_FIELD0_RUNTIME_ARRAY;
	}

	ae2f_ifnezerr_strict(rdwr_arr->m_info.m_arr.m_dcr && aclty_build_dcr(
				&__get_type_uniques(h_ctx)[rdwr_arr->m_info.m_arr.m_dcr]
				, rdwr_arr->m_type_id
				, h_ctx
				)) return 0;

	return rdwr_arr;
}

aclty_t* aclty_cfg_arr_dcr(
		aclty_t* ae2f_restrict	rdwr_arr,
		const enum SpvDecoration_	c_dcr,
		const h_aclspv_ctx_t		h_ctx
		) {
	aclty_t* ae2f_restrict r;
	aclspv_wrd_t c_idx_arr;

	ae2f_ifezerr(rdwr_arr) {
		_aclctx_err(h_ctx, ACLSPV_COMPILE_PRM_INVAL_NIL);
		return 0;
	}

	ae2f_ifnezerr_strict(rdwr_arr->m_class != ACLTY_ARR) {
		_aclctx_err(h_ctx, ACLSPV_COMPILE_CXTP_TYINVL_ARR_DCR);
		return 0;
	}

	/** s_ret_new below may grow the type array, so the caller's pointer
	 * cannot be used after it: remember the array's slot instead. */
	c_idx_arr = (aclspv_wrd_t)(rdwr_arr - __get_type_uniques(h_ctx));

	if(rdwr_arr->m_info.m_arr.m_dcr) {
		aclty_t* g;
		if((g = aclty_get_dcr(
						&__get_type_uniques(h_ctx)[rdwr_arr->m_info.m_arr.m_dcr]
						, (aclspv_wrd_t)c_dcr
						, h_ctx)))
			return g;
	}

	{
		struct __ret ID;
		aclty_t TAR;
		aclmemzero(&TAR, sizeof(TAR));

		TAR.m_class	= ACLTY_DCR;
		TAR.m_info.m_dcr.m_op		= (aclspv_wrd_t)c_dcr;
		TAR.m_info.m_dcr.m_nxt		= 0;

		ID = s_ret_new(h_ctx, &TAR, h_ctx->m_id++, 1);
		unless(ID.m_id)	return 0;

		r = aclty_find(ID.m_id, h_ctx);
	}

	ae2f_ifezerr(r)	return 0;

	rdwr_arr = &__get_type_uniques(h_ctx)[c_idx_arr];

	++rdwr_arr->m_info.m_arr.m_num_dcr;
	unless(rdwr_arr->m_info.m_arr.m_dcr) {
		rdwr_arr->m_info.m_arr.m_dcr = (aclspv_wrd_t)(r - __get_type_uniques(h_ctx));
		return r;
	}

	return s_dcr_insert_invoke(
			(aclspv_wrd_t)c_dcr
			, r
			, &(__get_type_uniques(h_ctx)[rdwr_arr->m_info.m_arr.m_dcr])
			, h_ctx
			);
}

aclty_t* aclty_cfg_arr(
		const aclspv_id_t	c_type_elm,
		const aclconst_specsz	c_num_arr,
		const h_aclspv_ctx_t	h_ctx
		) {
	return aclty_cfg_arr2(c_type_elm, c_num_arr, 0xFFFFFFFF, h_ctx);
}

aclty_t* aclty_cfg_arr2(
		const aclspv_id_t	c_type_elm,
		const aclconst_specsz	c_num_arr,
		const aclspv_wrdcount_t	c_stride,
		const h_aclspv_ctx_t	h_ctx
		) {
	aclty_t            tar;
	aclconst_specsz		size_elm;
	aclspv_id_t		size_ty;

	aclmemzero(&tar, sizeof(tar));

	/** a descriptor array: the element is an opaque resource, so the array
	 * has a COUNT but no byte layout. */
	if(aclty_is_opaque_resource(c_type_elm, h_ctx)) {
		struct __ret ID;

		/** a spec-length descriptor array is not a runtime descriptor array;
		 * the runtime form has neither an id nor a literal count. */
		if(c_num_arr.m_id) {
			err_puts("a spec-length descriptor array is not supported");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
			return 0;
		}

		unless(c_stride == 0xFFFFFFFF) {
			err_puts("a descriptor array has no byte stride");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
			return 0;
		}

		tar.m_class		= ACLTY_ARR;
		tar.m_info.m_arr.m_type	= c_type_elm;
		tar.m_info.m_arr.m_num	= c_num_arr;
		tar.m_alignof		= 0;
		tar.m_sizeof.m_id	= 0;
		aclconst_specsz_set_wrd(&tar.m_sizeof, 0);
		tar.m_field0		|= ACLTY_FIELD0_NOPOD;

		ID = s_ret_new(h_ctx, &tar, 0, 1);
		ae2f_ifezerr(ID.m_id) return 0;

		return aclty_find(ID.m_id, h_ctx);
	}

	/** Vulkan forbids nesting arrays of opaque resources. */
	{
		aclty_t* ae2f_restrict p_elm = aclty_find(c_type_elm, h_ctx);

		if(p_elm && p_elm->m_class == ACLTY_ARR
				&& aclty_is_nopod(c_type_elm, h_ctx)) {
			err_puts("a nested opaque array is not allowed");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
			return 0;
		}
	}

	size_ty = aclty_mk_default(
			aclty_get_sclr_uint(
				h_ctx->m_usrcfg.m_byte_size_type << 3
				)
			, h_ctx
			);

	ae2f_ifezerr(size_ty) {
		err_puts("size_ty is 0");
		return 0;
	}

	if(c_num_arr.m_id) {
		tar.m_info.m_arr.m_num.m_id		= c_num_arr.m_id;
	} else ae2f_ifneznrm(c_num_arr.m_lit.m_max) {
		ae2f_ifezerr(tar.m_info.m_arr.m_num.m_id = aclval_cfg_by_enum(
					c_num_arr.m_lit.m_max
					, h_ctx
					, (enum ACLSPV_ID_)size_ty)) return 0;
	}	/** trust it is going to be runtime array */ 

	tar.m_class		= ACLTY_ARR;
	tar.m_info.m_arr.m_type	= c_type_elm;
	tar.m_alignof		= aclty_getalign(c_type_elm, h_ctx);

	/** a SPELLED step replaces the derived element step, so the array's
	 * size, and its identity, carry it from the start. */
	if(c_stride != 0xFFFFFFFF) {
		size_elm.m_id = 0;
		size_elm.m_lit.m_max = c_stride;
	} else {
		size_elm = aclconst_alignup1(
				aclty_getsize(c_type_elm, h_ctx)
				, tar.m_alignof
				, h_ctx
				);
	}

#define	__MUL(r, c_x, c_y)							\
	{									\
		(r).m_id = 0;							\
		(r).m_lit.m_max = (c_x).m_lit.m_max * (c_y).m_lit.m_max;	\
	}

	_aclconst_specsize_op2(
			L
			, tar.m_sizeof
			, size_elm
			, c_num_arr
			, SpvOpIMul
			, __MUL
			, h_ctx
			);
#undef	__MUL

	{
		const struct __ret ID = s_ret_new(h_ctx, &tar, 0, 1);
		ae2f_ifezerr(ID.m_id)		return 0;

		return aclty_find(ID.m_id, h_ctx);
	}
}
#endif
