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

#include "./args.h"
#include "./args/flat.h"
#include "./args/noperspective.h"

#include <ae2f/pat/dbg.h>
#include <ae2f/cc/arg_sarr.h>

#include <aclutil/scale.h>
#include <aclutil/emitx.h>

#include <aclty.h>
#include <aclval.h>
#include <aclval/bind.h>

#include <aclspv.h>
#include <aclmem.h>

#include <aclctx/extension.h>
#include <aclctx/capability.h>
#include <aclctx/vendor.h>
#include <aclcfg/vk.h>
#include <acldiag/loc.h>

#include <aclctx/err.h>
#include <aclctx/untyped.h>
#include <aclctx/id.h>

#include <aclcur/common.h>
#include <aclcur/load.h>
#include <aclcur/reg/var.h>
#include <aclcur/reg/view.h>

#include <aclval.h>

#include <aclattr/storage_class.h>
#include <aclattr/visit_all.h>
#include <aclattr/execmodel.h>
#if	__ACLSPV_SUPPORT_QCOM
#include <aclattr/qcom.h>
#endif
#include <aclattr/arr_stride.h>
#include <aclattr/location.h>
#include <aclattr/layout.h>
#include <aclscan/scan.h>



/** aclspv_wrd_t* */
static enum CXChildVisitResult s_attr_tag_u32(
		CXCursor		h_cur,
		CXClientData		h_data,
		const char* const	c_tag,
		aclspv_wrd_t		c_tag_n
		) {
	struct aclscan_wrd* ae2f_restrict B = h_data;
	CXString		TEXT;
	const char*		src;

	unless(h_cur.kind == CXCursor_AnnotateAttr)
		return CXChildVisit_Recurse;

	TEXT = clang_getCursorSpelling(h_cur);
	src = clang_getCString(TEXT);

	if(!src) {
		clang_disposeString(TEXT);
		return CXChildVisit_Recurse;
	}

	if(aclscan_tag_u32_at(B->m_ctx, h_cur, src, (aclspv_wrd_t)strlen(src)
			, c_tag, c_tag_n
			, &B->m_value) != ACLSCAN_OK) {
		clang_disposeString(TEXT);
		return CXChildVisit_Continue;
	}

	clang_disposeString(TEXT);
	return CXChildVisit_Break;
}

static enum CXChildVisitResult	s_attr_bltin(
		CXCursor h_cur,
		ae2f_unused CXCursor h_parent,
		CXClientData ae2f_restrict h_data) {
	(void)h_parent;
	return s_attr_tag_u32(h_cur, h_data, "aclspv_bltin"
			, (aclspv_wrd_t)(sizeof("aclspv_bltin") - 1u));
}

static enum CXChildVisitResult	s_attr_set(
		CXCursor h_cur,
		ae2f_unused CXCursor h_parent,
		CXClientData ae2f_restrict h_data) {
	(void)h_parent;
	return s_attr_tag_u32(h_cur, h_data, "aclspv_set"
			, (aclspv_wrd_t)(sizeof("aclspv_set") - 1u));
}

static enum CXChildVisitResult	s_attr_bind_idx(
		CXCursor h_cur,
		ae2f_unused CXCursor h_parent,
		CXClientData ae2f_restrict h_data) {
	(void)h_parent;
	return s_attr_tag_u32(h_cur, h_data, "aclspv_bind_idx"
			, (aclspv_wrd_t)(sizeof("aclspv_bind_idx") - 1u));
}

/** the index chain an argument register's pointer value needs instead of a
 * plain pointer copy.
 *
 * a storage-buffer (or workgroup) pointer argument is materialised as an
 * OpVariable whose pointee is a single-member wrapper struct (the Vulkan
 * block idiom) while the register's logical type is `ptr<SC,L>`. the
 * register's native view (m_id_native) carries member 0's type; the pointer
 * value is that member's address:
 *
 *   - `struct T*` -> `struct { struct T }`: one index, member 0.
 *   - `T*`        -> `struct { T[] }`:      two indices, member 0 (the
 *                                           runtime array), then element 0.
 *
 * the register's value is therefore NOT the variable id: it is the address
 * the chain lands on, taking the same shape as the subscript carve's chain.
 *
 * only the pointer argument idiom is descended; an array-typed logical
 * argument (whose value is not an address) keeps the historical copy.
 *
 * @param c_mbr0 member 0's type id (the native view's m_ty), 0 when the
 * register has no wrapper.
 * @return 1 and fills the shared i32 0 constant id, plus the index count
 * (1 or 2), when the descent applies.
 * */
static aclspv_bool_t	s_argv_load_chain(
		const aclspv_id_t	c_mbr0,
		const aclspv_id_t	c_logical_ty,
		h_aclspv_ctx_t		h_ctx,
		aclspv_id_t* ae2f_restrict	rdwr_idx0,
		aclspv_wrd_t* ae2f_restrict	rdwr_num_idx
		) {
	const aclty_t* ae2f_restrict P_LOGICAL;
	const aclty_t* ae2f_restrict P_M0;
	aclspv_id_t	id_log;

	if(!c_mbr0)
		return 0;

	P_LOGICAL	= aclty_find(c_logical_ty, h_ctx);

	/** only the pointer argument idiom: the register's logical type is
	 * `ptr<SC,L>`; its value denotes the address of L. */
	if(!P_LOGICAL || P_LOGICAL->m_class != ACLTY_PTR)
		return 0;

	id_log		= P_LOGICAL->m_info.m_ptr.m_type;

	P_M0		= aclty_find(c_mbr0, h_ctx);

	/** member 0 is a BUILTIN scalar or vector (`struct { T }` around a `T*`
	 * whose T is `int`, `float`, ...): those have no type node, so
	 * aclty_find answers null. the wrapper is still the one-index form, and
	 * the only thing left to compare is the id itself. reporting 0 here is
	 * what made the caller fall back to a plain OpCopyObject of the
	 * wrapper-typed variable, i.e. a pointer value whose operand type does
	 * not match its result type. */
	if(!P_M0) {
		if(c_mbr0 != id_log)
			return 0;

		*rdwr_num_idx	= 1;
	}
	else if(P_M0->m_class == ACLTY_ARR) {
		/** `T* -> struct { T[] }`: member 0, then element 0. */
		if(P_M0->m_info.m_arr.m_type != id_log)
			return 0;

		*rdwr_num_idx	= 2;
	} else if(c_mbr0 == id_log) {
		/** `struct T* -> struct { struct T }`: member 0 only. */
		*rdwr_num_idx	= 1;
	} else {
		return 0;
	}

	ae2f_ifezerr(*rdwr_idx0 = aclutil_mk_constant_val_id(0, h_ctx))
		return 0;

	return 1;
}

/** POINTER-flavored argument load: an entry-point arg register IS its
 * interface variable (m_id == the OpVariable result id), so "loading"
 * it copies the pointer — the result is a non-dominating alias of the
 * same storage. a pointer copy is not a memory read, so the explicit
 * (volatile) variant is the same op, matching the logical-addressing
 * model.
 *
 * when the variable's storage type is a wrapped single-member struct but
 * the register's logical type is the plain pointee pointer, the copy's
 * operand type would not match its result type — the address of the
 * wrapper's member 0 (element 0 for the runtime array idiom) is
 * materialised instead (see s_argv_load_chain). */
static aclspv_compile_t	s_argv_emit_load(aclspv_id_t c_id, h_aclspv_ctx_t h_ctx) {
	aclcur_t* ae2f_restrict p;
	aclcur_t* ae2f_restrict p_reg;

	ae2f_ifezerr(p = aclcur_get_node(c_id, h_ctx))
		return ACLSPV_COMPILE_UNHANDLED;
	ae2f_ifnezerr_strict(p->m_class != ACLCUR_LOAD)
		return ACLSPV_COMPILE_UNHANDLED;
	ae2f_ifezerr(p_reg = aclcur_get_node(p->m_d.m_load.m_reg, h_ctx))
		return ACLSPV_COMPILE_UNHANDLED;
	ae2f_ifnezerr_strict(p_reg->m_class != ACLCUR_REG)
		return ACLSPV_COMPILE_UNHANDLED;

	/** an untyped pointer variable IS the pointer value: copy it, never load
	 * the descriptor behind it. */
	{
		aclty_t* ae2f_restrict p_ty = aclty_find(p_reg->m_ty, h_ctx);

		if(p_ty && p_ty->m_class == ACLTY_UNTYPED_PTR) {
			const aclty_id_t DT = aclctx_untyped_dt_get(
					h_ctx, aclcur_reg_box_addr(p_reg->m_id, h_ctx));


			ae2f_ifezerr(h_ctx->m_count.m_fnimpl = aclutil_emitx_4(
						&h_ctx->m_section.m_fnimpl
						, h_ctx->m_count.m_fnimpl
						, SpvOpCopyObject
						, p_reg->m_ty
						, c_id
						, aclcur_reg_box_addr(p_reg->m_id, h_ctx)))
				return ACLSPV_COMPILE_ALLOC_FAILED;

			if(DT && aclctx_untyped_dt_set(h_ctx, c_id, DT))
				return h_ctx->m_err;

			return ACLSPV_COMPILE_OK;
		}
	}

	/** a UniformConstant opaque handle is a VALUE: the variable is the pointer
	 * it lives behind, so the load reads it out. */
	if(aclty_is_opaque_resource(p_reg->m_ty, h_ctx)) {
		ae2f_ifezerr(h_ctx->m_count.m_fnimpl = aclutil_emitx_4(
					&h_ctx->m_section.m_fnimpl
					, h_ctx->m_count.m_fnimpl
					, SpvOpLoad
					, p_reg->m_ty
					, c_id
					, aclcur_reg_box_addr(p_reg->m_id, h_ctx)))
			return ACLSPV_COMPILE_ALLOC_FAILED;

		return ACLSPV_COMPILE_OK;
	}

	/** a descriptor array is an addressable resource, not a loadable value:
	 * its element is reached through OpAccessChain. */
	{
		aclty_t* ae2f_restrict p_ty = aclty_find(p_reg->m_ty, h_ctx);

		if(p_ty && p_ty->m_class == ACLTY_ARR
				&& aclty_is_nopod(p_reg->m_ty, h_ctx)) {
			err_puts("[args] an opaque descriptor array has no loadable value");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
			return ACLSPV_COMPILE_UNHANDLED;
		}
	}

	{
		aclspv_id_t IDX0;
		aclspv_wrd_t NUM_IDX;
		aclcur_t* ae2f_restrict p_native = p_reg->m_d.m_reg.m_id_native
				? aclcur_get_node(p_reg->m_d.m_reg.m_id_native, h_ctx)
				: 0;

		if(s_argv_load_chain(
					p_native ? p_native->m_ty : 0
					, p_reg->m_ty
					, h_ctx
					, &IDX0
					, &NUM_IDX
					)) {
			/** two indices (member 0 then element 0) for the runtime
			 * array wrapper; one (member 0) for the struct wrapper. */
			if(NUM_IDX >= 2) {
				ae2f_ifezerr(h_ctx->m_count.m_fnimpl = aclutil_emitx_6(
							&h_ctx->m_section.m_fnimpl
							, h_ctx->m_count.m_fnimpl
							, SpvOpAccessChain
							, p_reg->m_ty
							, c_id
							, aclcur_reg_box_addr(p_reg->m_id, h_ctx)
							, IDX0
							, IDX0
							)) return ACLSPV_COMPILE_ALLOC_FAILED;
			} else {
				ae2f_ifezerr(h_ctx->m_count.m_fnimpl = aclutil_emitx_5(
							&h_ctx->m_section.m_fnimpl
							, h_ctx->m_count.m_fnimpl
							, SpvOpAccessChain
							, p_reg->m_ty
							, c_id
							, aclcur_reg_box_addr(p_reg->m_id, h_ctx)
							, IDX0
							)) return ACLSPV_COMPILE_ALLOC_FAILED;
			}
		} else {
			ae2f_ifezerr(h_ctx->m_count.m_fnimpl = aclutil_emitx_4(
						&h_ctx->m_section.m_fnimpl
						, h_ctx->m_count.m_fnimpl
						, SpvOpCopyObject
						, p_reg->m_ty
						, c_id
						, aclcur_reg_box_addr(p_reg->m_id, h_ctx)
						)) return ACLSPV_COMPILE_ALLOC_FAILED;
		}
	}

	return ACLSPV_COMPILE_OK;
}

/* ─────────────────────────────────────────────────────────────────────
 * stage 1 — resolve the argument's type.
 *
 * decides
 *   var_type_id     : the logical argument type, from the cursor
 *   var_elm_type_id : the type the interface variable is declared with
 *
 * the vulkan block idiom lives here: a storage-buffer / workgroup pointer
 * is materialised as an OpVariable whose pointee is a single-member
 * wrapper struct.
 * ───────────────────────────────────────────────────────────────────── */
static aclspv_compile_t s_arg_ty(
		h_aclspv_ctx_t CTX,
		CXCursor h_cur,
		CXType PARAM_TY,
		aclspv_wrd_t c_storage_class,
		aclspv_id_t ae2fcc_arg_sarr_restrict(r_var_type_id, 1),
		aclspv_id_t ae2fcc_arg_sarr_restrict(r_var_elm_type_id, 1)
		) {
	const aclspv_wrd_t storage_class = c_storage_class;
	aclty_mk_by_cursor_default_t CFG;

	/** from cursor */
	aclspv_id_t var_type_id = 0;
	aclspv_id_t var_elm_type_id = 0;

	/** this call site has a storage class but no layout of its own: leave the
	 * layout ABSENT so `aclty_mk_by_cursor_default3` applies the fallback. */
	CFG = aclty_mk_by_default_default(CTX);
	CFG.m_storage_class = (enum SpvStorageClass_)storage_class;
	CFG.m_layout = ACLSPV_LAYOUT_MAX;

	switch(storage_class) {
		default:
		case SpvStorageClassMax:
			acldiag_reject_cursor_point(CTX, h_cur
					, ACLSPV_DIAG_CODE_STORAGE_CLASS_UNDEFINED
					, "the argument has no usable storage class"
					, (aclspv_wrd_t)(sizeof(
							"the argument has no usable storage class") - 1u));
			return ACLSPV_COMPILE_REJECT;

			/** 
			 * those are expected to be 
			 * - a pointer to a struct
			 * - a pointer to anything
			 * - an array to something
			 *
			 * on struct: this should be understood as a layout.
			 * on anything: this should be understood as a runtime array
			 **/
		case SpvStorageClassStorageBuffer:

			/*** Extension Default **/
			ae2f_ifezerr(aclctx_add_extension_by_flag_cursor(CTX, "SPV_KHR_storage_buffer_storage_class", h_cur)) {
				return ACLSPV_COMPILE_UNHANDLED;
			}

			ae2f_ifezerr(var_type_id = aclty_mk_by_cursor_default3(
						h_cur
						, PARAM_TY
						, CTX
						, CFG
						)) {
				return ACLSPV_COMPILE_UNHANDLED;
			}

			{
				aclty_t* ae2f_restrict p_ty = aclty_find(var_type_id, CTX);
				ae2f_ifezerr(p_ty) {
					return ACLSPV_COMPILE_UNHANDLED;
				}

				if(p_ty->m_class == ACLTY_UNTYPED_PTR) {
					if(CTX->m_usrcfg.m_ver_spv
							< aclspv_ver_spv(1, 4)) {
						err_puts("[args] an untyped pointer entry needs SPIR-V 1.4");
						return ACLSPV_COMPILE_UNHANDLED;
					}

					if(aclcfg_vk_untyped_pointers(CTX, h_cur))
						return ACLSPV_COMPILE_UNHANDLED;

					var_elm_type_id = var_type_id;
					break;
				}

				switch(p_ty->m_class) {
					/** T[] -> struct { T[] } */
					case ACLTY_ARR:
						var_elm_type_id = var_type_id;
						ae2f_ifezerr(var_elm_type_id = aclty_mk_struct_single_blk(
									var_elm_type_id
									, ACLTY_STRUCT_FIELD0_BLOCK
									, 0
									, CTX
									)) {
							return ACLSPV_COMPILE_UNHANDLED;
						}

						break;

						/** 
						 * struct T* -> struct { struct T } 
						 * T* -> struct { T[] }
						 * */
					case ACLTY_PTR:
						{
							const aclspv_id_t	id_elm = p_ty->m_info.m_ptr.m_type;
							aclty_t* ae2f_restrict p_elm = aclty_find(id_elm, CTX);

							ae2f_ifnezerr_strict(!p_elm && id_elm >= ACLSPV_ID_END) {
								return ACLSPV_COMPILE_UNHANDLED;
							}

							if(p_elm && p_elm->m_class == ACLTY_STRUCT) {
								ae2f_ifezerr(var_elm_type_id = aclty_mk_struct_single_blk(
											id_elm
											, ACLTY_STRUCT_FIELD0_BLOCK
											, 0
											, CTX
											)) {
									return ACLSPV_COMPILE_UNHANDLED;
								}
							} else {
								aclconst_specsz a;
								a.m_id = 0;
								a.m_lit.m_max = 0;

								/** the runtime array's step is the DECLARATION's
								 * when it names one: the host side of the
								 * buffer may pack the elements differently. */
								ae2f_ifezerr(var_elm_type_id = aclty_mk_arr4(
											id_elm
											, a
											, 4
											, aclattr_find_arr_stride(h_cur, PARAM_TY, CTX)
											, CTX
											)) {
									return ACLSPV_COMPILE_UNHANDLED;
								}

								ae2f_ifezerr(var_elm_type_id = aclty_mk_struct_single_blk(
											var_elm_type_id
											, ACLTY_STRUCT_FIELD0_BLOCK
											, 0
											, CTX
											)) {
									return ACLSPV_COMPILE_UNHANDLED;
								}
							}
						}
						break;

					case ACLTY_STRUCT:
					case ACLTY_UNTYPED_PTR:
					case ACLTY_DCR:
					case ACLTY_FN:
					case ACLTY_FN_ARG:
					case ACLTY_VEC:
					case ACLTY_RESERVED:
					case ACLTY_STRUCT_MBR:
					case ACLTY_MAT:
					case ACLTY_NBAR:
					case ACLTY_EVENT:
					case ACLTY_ACCEL:
					case ACLTY_IMG:
					case ACLTY_IMG_CL:
					case ACLTY_SAMPLER:
					case ACLTY_SAMPLED_IMG:
					default:
						return ACLSPV_COMPILE_UNHANDLED;
				}

			}

			break;

			/** a push-constant argument is a pointer to its own block:
			 * the user's struct is the payload, so the padding is the
			 * user's to control — per entry point, per argument. the
			 * variable's pointee is a single-member Block wrapper (the
			 * Vulkan idiom), exactly like a storage-buffer argument. */
		case SpvStorageClassPushConstant:
			ae2f_ifezerr(var_type_id = aclty_mk_by_cursor_default3(
						h_cur
						, PARAM_TY
						, CTX
						, CFG
						)) {
				return ACLSPV_COMPILE_UNHANDLED;
			}

			{
				aclty_t* ae2f_restrict p_ty = aclty_find(var_type_id, CTX);
				aclty_t* ae2f_restrict p_elm;

				ae2f_ifezerr(p_ty) {
					return ACLSPV_COMPILE_UNHANDLED;
				}

				ae2f_ifnezerr_strict(p_ty->m_class != ACLTY_PTR) {
					err_prefix(0);
					err_puts("a push constant argument must be a pointer to a struct\n");
					return ACLSPV_COMPILE_UNHANDLED;
				}

				p_elm = aclty_find(p_ty->m_info.m_ptr.m_type, CTX);

				ae2f_ifnezerr_strict(!p_elm || p_elm->m_class != ACLTY_STRUCT) {
					err_prefix(0);
					err_puts("a push constant pointer must point to a struct\n");
					return ACLSPV_COMPILE_UNHANDLED;
				}

				ae2f_ifezerr(var_elm_type_id = aclty_mk_struct_single_blk(
							p_ty->m_info.m_ptr.m_type
							, ACLTY_STRUCT_FIELD0_BLOCK
							, 0
							, CTX
							)) {
					return ACLSPV_COMPILE_UNHANDLED;
				}
			}

			break;

		case SpvStorageClassInput:
		case SpvStorageClassOutput:
			ae2f_ifezerr(var_type_id = aclty_mk_by_cursor_default3(
						h_cur
						, PARAM_TY
						, CTX
						, CFG
						)) {
				return ACLSPV_COMPILE_UNHANDLED;
			}

			{
				aclty_t* ae2f_restrict p_ty = aclty_find(var_type_id, CTX);
				ae2f_ifezerr(p_ty) {
					return ACLSPV_COMPILE_UNHANDLED;
				}

				ae2f_ifnezerr_strict(p_ty->m_class != ACLTY_PTR) {
					return ACLSPV_COMPILE_UNHANDLED;
				}

				{
					aclty_t* ae2f_restrict p_elm = aclty_find(p_ty->m_info.m_ptr.m_type, CTX);

					ae2f_ifnezerr_strict(!p_elm && p_ty->m_info.m_ptr.m_type >= ACLSPV_ID_END) {
						return ACLSPV_COMPILE_UNHANDLED;
					}

					var_elm_type_id = p_ty->m_info.m_ptr.m_type;
				}
			}

			ae2f_ifezerr(aclty_getsize(var_elm_type_id, CTX).m_id || aclty_getsize(var_elm_type_id, CTX).m_lit.m_max) {
				err_prefix(0);
				err_call(fprintf, (
							stderr
							, "input/output type must have a fixed size (type id %lu)\n"
							, (unsigned long)var_type_id)
						);
				return ACLSPV_COMPILE_UNHANDLED;
			}

			break;

			/**
			 * for uniform constant
			 * 
			 * std140 is natively supported.
			 * std430 could be supported under extension & core feature of vulkan
			 * */
		case SpvStorageClassUniform:
			switch(aclattr_get_layout(h_cur, PARAM_TY, CTX)) {
				case ACLSPV_LAYOUT_STD430:
					/** standard layout under vulkan 1.2 */
					if(CTX->m_usrcfg.m_ver_vk < aclspv_ver_vk2(1, 2)) ae2f_ifezerr(aclctx_add_extension_by_flag_cursor(
								CTX
								, "VK_KHR_uniform_buffer_standard_layout"
								, h_cur)) {
						return ACLSPV_COMPILE_UNHANDLED;
					}

					break;

				case ACLSPV_LAYOUT_STD140:
					break;	/** nothing wrong here - that's how uniform works */

				default:
					/** idk what this is */
					return ACLSPV_COMPILE_UNHANDLED;
			}

			ae2f_fallthrough;

			/** 
			 * those are expected to be 
			 * - a pointer to a struct
			 * - a pointer to anything
			 * - an array of something
			 *
			 * and pointee should have constant size
			 *
			 * on struct: this should be understood as a layout.
			 * on anything: this should be understood as a thing inside a struct
			 **/
		case SpvStorageClassWorkgroup:
			/** the task payload is a workgroup-scoped storage the TaskEXT
			 * hands to MeshEXT: same shape as a Workgroup argument, but
			 * spir-v places no explicit-layout capability on it. */
		case SpvStorageClassTaskPayloadWorkgroupEXT:
			/** the ray tracing interface classes: the payload / callable data
			 * / hit attribute a ray stage hands on or receives, and the shader
			 * record buffer. same shape as a Workgroup argument; none of them
			 * carries the explicit-layout rule. */
		case SpvStorageClassRayPayloadKHR:
		case SpvStorageClassIncomingRayPayloadKHR:
		case SpvStorageClassCallableDataKHR:
		case SpvStorageClassIncomingCallableDataKHR:
		case SpvStorageClassHitAttributeKHR:
		case SpvStorageClassShaderRecordBufferKHR:
			ae2f_ifezerr(var_type_id = aclty_mk_by_cursor_default3(
						h_cur
						, PARAM_TY
						, CTX
						, CFG
						)) {
				return ACLSPV_COMPILE_UNHANDLED;
			}

			{
				aclty_t* ae2f_restrict p_ty = aclty_find(var_type_id, CTX);

				/** 
				 * any fixed-size type is accepted here:
				 *   struct | int | float | vector | constant-size array.
				 *
				 * a builtin scalar | vector has no type node (p_ty == 0) and is
				 * already fixed-size, so it is taken as-is.
				 *
				 * a runtime-sized array (`T[]` without specid) and anything else
				 * abstract is rejected by the size guard below.
				 **/
				var_elm_type_id = var_type_id;

				/** p_ty is 0 for a builtin scalar | vector (see above), so
				 * the node is only inspected when it actually exists. */
				ae2f_ifnezerr(p_ty && p_ty->m_type_id) switch((aclspv_wrd_t)p_ty->m_class) {
					/** T[] -> struct { T[] } */
					case ACLTY_ARR:
						ae2f_ifezerr(var_elm_type_id = aclty_mk_struct_single_blk(
									var_elm_type_id
									, ACLTY_STRUCT_FIELD0_BLOCK
									, 0
									, CTX
									)) {
							return ACLSPV_COMPILE_UNHANDLED;
						}

						break;

						/** 
						 * T* -> struct { T }
						 * */
					case ACLTY_PTR:
						{
							aclty_t* ae2f_restrict p_elm = aclty_find(p_ty->m_info.m_ptr.m_type, CTX);
							ae2f_ifnezerr_strict(!p_elm && p_ty->m_info.m_ptr.m_type >= ACLSPV_ID_END) {
								return ACLSPV_COMPILE_UNHANDLED;
							}

							var_elm_type_id = p_ty->m_info.m_ptr.m_type;
							ae2f_ifezerr(var_elm_type_id = aclty_mk_struct_single_blk(
										var_elm_type_id
										, ACLTY_STRUCT_FIELD0_BLOCK
										, 0
										, CTX
										)) {
								return ACLSPV_COMPILE_UNHANDLED;
							}
						}
						break;

					case ACLTY_MAT:
					case ACLTY_NBAR:
					case ACLTY_EVENT:
					default:
						/** fixed-size value (struct, vector, ...): used as-is. */
						break;
				}
			}

			ae2f_ifezerr(aclty_getsize(var_elm_type_id, CTX).m_id || aclty_getsize(var_elm_type_id, CTX).m_lit.m_max) {
				err_prefix(0);
				err_call(fprintf, (stderr, "workgroup/uniform type must have a fixed size (type id %lu)\n", (unsigned long)var_elm_type_id));
				return ACLSPV_COMPILE_UNHANDLED;
			}

			break;

			/** a UniformConstant argument is an opaque resource HANDLE, not a
			 * pointer: the C surface spells the image/sampler/sampled-image, or
			 * a fixed descriptor array of them, directly. the variable is the
			 * pointer the handle lives behind; that pointer is built in the
			 * variable stage. */
		case SpvStorageClassUniformConstant:
			ae2f_ifezerr(var_type_id = aclty_mk_by_cursor_default3(
						h_cur
						, PARAM_TY
						, CTX
						, CFG
						)) {
				return ACLSPV_COMPILE_UNHANDLED;
			}

			{
				aclty_t* ae2f_restrict p_ty = aclty_find(var_type_id, CTX);

				if(aclty_is_opaque_resource(var_type_id, CTX)) {
					var_elm_type_id = var_type_id;
					break;
				}

				/** descriptor-heap image handle: an untyped pointer. the
				 * variable is OpUntypedVariableKHR, not OpVariable+OpLoad. */
				if(p_ty && p_ty->m_class == ACLTY_UNTYPED_PTR) {
					if(CTX->m_usrcfg.m_ver_spv
							< aclspv_ver_spv(1, 4)) {
						err_puts("[args] an untyped pointer entry needs SPIR-V 1.4");
						return ACLSPV_COMPILE_UNHANDLED;
					}

					if(aclcfg_vk_descriptor_heap(CTX, h_cur))
						return ACLSPV_COMPILE_UNHANDLED;

					var_elm_type_id = var_type_id;
					break;
				}

				/** a fixed descriptor array of opaque resources. */
				if(p_ty && p_ty->m_class == ACLTY_ARR
						&& aclty_is_nopod(var_type_id, CTX)) {
					var_elm_type_id = var_type_id;
					break;
				}

				err_prefix(0);
				err_puts("a UniformConstant argument must be an opaque resource or a descriptor array\n");
				return ACLSPV_COMPILE_UNHANDLED;
			}
	}
	*r_var_type_id		= var_type_id;
	*r_var_elm_type_id	= var_elm_type_id;

	return ACLSPV_COMPILE_OK;
}


/* ─────────────────────────────────────────────────────────────────────
 * stage 2 — emit the interface variable and its decorations.
 *
 * fills
 *   var_id, var_native_type_id
 *
 * the descriptor set / binding are resolved and emitted here too, but
 * they are local to this stage.
 * ───────────────────────────────────────────────────────────────────── */
static aclspv_compile_t s_arg_var(
		struct aclemit_fndecl_entp_arg_data_vk* ae2f_restrict DAT,
		CXCursor h_cur,
		aclspv_wrd_t c_storage_class,
		aclspv_id_t c_var_elm_type_id,
		aclspv_id_t ae2fcc_arg_sarr_restrict(r_var_id, 1),
		aclspv_id_t ae2fcc_arg_sarr_restrict(r_var_native_type_id, 1)
		) {
	h_aclspv_ctx_t CTX = DAT->m_ctx;
	const aclspv_wrd_t storage_class = c_storage_class;
	const aclspv_id_t var_elm_type_id = c_var_elm_type_id;

	/** global: variable id */
	aclspv_id_t var_id = 0;
	/** global: variable as native */
	aclspv_id_t var_native_type_id = 0;

	/** for bindables only */
	aclspv_wrd_t bind_set = 0xFFFFFFFF;
	aclspv_wrd_t bind_idx = 0xFFFFFFFF;

	struct aclscan_wrd BSET;
	struct aclscan_wrd BIDX;

	DAT->m_bind_set = ACLCUR_BOX_BIND_NONE;
	DAT->m_bind_idx = ACLCUR_BOX_BIND_NONE;

	switch(storage_class) {
		default:
		case SpvStorageClassMax:
			ae2fpat_assertassume_strict(0 && "Storage Class Undefined && dead code");
			ae2f_unreachable();


		case SpvStorageClassPushConstant:
			/** one push-constant variable per argument. the pointee is the
			 * Block wrapper s_arg_ty built around the user's struct, so the
			 * block layout (and its padding) is the argument's own. */
			ae2f_ifezerr(var_native_type_id = aclty_mk_ptr(
						var_elm_type_id
						, SpvStorageClassPushConstant
						, CTX)) {
				return ACLSPV_COMPILE_UNHANDLED;
			}

			ae2f_ifezerr(CTX->m_count.m_vars = aclutil_emitx_4(
						&CTX->m_section.m_vars
						, CTX->m_count.m_vars
						, SpvOpVariable
						, var_native_type_id
						, var_id = aclctx_newid(CTX)
						, SpvStorageClassPushConstant
						)) {
				return ACLSPV_COMPILE_UNHANDLED;
			}

			break;

			/** bindables: much be identical under same descriptor set */
		case SpvStorageClassUniformConstant:
		case SpvStorageClassUniform:
		case SpvStorageClassStorageBuffer:
			{
				aclty_t* ae2f_restrict p_untyped
					= aclty_find(var_elm_type_id, CTX);
				const aclspv_bool_t c_untyped = (aclspv_bool_t)(
						p_untyped
						&& p_untyped->m_class == ACLTY_UNTYPED_PTR);

				if(c_untyped) {
					/** OpUntypedVariableKHR's result type is the untyped
					 * pointer itself, not a pointer to it. */
					var_native_type_id = var_elm_type_id;
				} else {
					var_native_type_id = aclty_mk_ptr(
							var_elm_type_id
							, (SpvStorageClass)storage_class
							, CTX
							);
				}

				ae2f_ifezerr(var_native_type_id) {
					return ACLSPV_COMPILE_UNHANDLED;
				}

				BSET.m_ctx = CTX;
				BSET.m_value = bind_set;
				clang_visitChildren(h_cur
						, s_attr_set
						, &BSET
						);
				bind_set = BSET.m_value;

				BIDX.m_ctx = CTX;
				BIDX.m_value = bind_idx;
				clang_visitChildren(h_cur
						, s_attr_bind_idx
						, &BIDX
						);
				bind_idx = BIDX.m_value;

				ae2f_ifnezerr_strict(bind_set != 0xFFFFFFFF && bind_idx == 0xFFFFFFFF) {
					return ACLSPV_COMPILE_UNHANDLED;
				}

				if(bind_set == 0xFFFFFFFF)
					bind_set = DAT->m_entp.m_descriptor_set;

				/** only when bindable set is not defined */
				if(bind_idx == 0xFFFFFFFF)
					bind_idx = aclval_inc_bind_last_index(bind_set, CTX);

				ae2f_ifnezerr_strict( 0xFFFFFFFF == bind_idx) {
					return ACLSPV_COMPILE_UNHANDLED;
				}

				ae2f_ifnezerr_strict( 0xFFFFFFFF == bind_set) {
					return ACLSPV_COMPILE_UNHANDLED;
				}

				ae2f_ifnezerr_strict( storage_class != aclval_cfg_bind_storage_class(
							bind_set
							, bind_idx
							, storage_class
							, CTX) ) {
					return ACLSPV_COMPILE_UNHANDLED;
				}

				ae2f_ifezerr(CTX->m_count.m_decorate = aclutil_emitx_4(
							/** Decorations::Descriptorsets */
							&CTX->m_section.m_decorate
							, CTX->m_count.m_decorate
							, SpvOpDecorate
							, var_id = aclctx_newid(CTX)
							, SpvDecorationDescriptorSet
							, bind_set
							)) {
					return ACLSPV_COMPILE_UNHANDLED;
				}

				ae2f_ifezerr(CTX->m_count.m_decorate = aclutil_emitx_4(
							/** Decorations::Binding */
							&CTX->m_section.m_decorate
							, CTX->m_count.m_decorate
							, SpvOpDecorate
							, var_id
							, SpvDecorationBinding
							, bind_idx
							)) {
					return ACLSPV_COMPILE_UNHANDLED;
				}

				/** hand the coordinate to s_arg_reg: the vectorisation pass
				 * re-binds the SAME descriptor with a wider pointee, and the
				 * syntax it would re-derive from is gone by then. */
				DAT->m_bind_set = bind_set;
				DAT->m_bind_idx = bind_idx;

				if(c_untyped) {
					const aclspv_id_t data_type = aclty_mk_untyped_data_by_cursor(
							h_cur
							, clang_getCursorType(h_cur)
							, CTX);

					if(!data_type && CTX->m_err)
						return ACLSPV_COMPILE_UNHANDLED;

					if(data_type) {
						ae2f_ifezerr(CTX->m_count.m_vars = aclutil_emitx_5(
									&CTX->m_section.m_vars
									, CTX->m_count.m_vars
									, SpvOpUntypedVariableKHR
									, var_native_type_id
									, var_id
									, storage_class
									, data_type)) {
							return ACLSPV_COMPILE_UNHANDLED;
						}

						if(aclctx_untyped_dt_set(CTX, var_id, data_type))
							return CTX->m_err;
					} else {
						ae2f_ifezerr(CTX->m_count.m_vars = aclutil_emitx_4(
									&CTX->m_section.m_vars
									, CTX->m_count.m_vars
									, SpvOpUntypedVariableKHR
									, var_native_type_id
									, var_id
									, storage_class)) {
							return ACLSPV_COMPILE_UNHANDLED;
						}
					}
				} else {
					ae2f_ifezerr(CTX->m_count.m_vars = aclutil_emitx_4(
								&CTX->m_section.m_vars
								, CTX->m_count.m_vars
								, SpvOpVariable
								, var_native_type_id
								, var_id
								, storage_class
								)) {
						return ACLSPV_COMPILE_UNHANDLED;
					}
				}
			}

			break;
		case SpvStorageClassWorkgroup:
		case SpvStorageClassTaskPayloadWorkgroupEXT:
		case SpvStorageClassRayPayloadKHR:
		case SpvStorageClassIncomingRayPayloadKHR:
		case SpvStorageClassCallableDataKHR:
		case SpvStorageClassIncomingCallableDataKHR:
		case SpvStorageClassHitAttributeKHR:
		case SpvStorageClassShaderRecordBufferKHR:
			{
				/** SPIR-V 1.4+ forbids Block on a Workgroup variable unless
				 * the explicit-layout capability is declared. the frontend
				 * wraps T[] / T* in a Block struct, so declare it here.
				 * the task payload and the ray classes carry no such rule. */
				const aclspv_bool_t c_exlayout = (aclspv_bool_t)(
						storage_class == SpvStorageClassWorkgroup
						&& CTX->m_usrcfg.m_ver_spv >= aclspv_ver_spv(1, 4));

				if(c_exlayout) {
					ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
								CTX
								, SpvCapabilityWorkgroupMemoryExplicitLayoutKHR
								, h_cur)) {
						return ACLSPV_COMPILE_UNHANDLED;
					}

					ae2f_ifezerr(aclctx_add_extension_by_flag_cursor(
								CTX
								, "SPV_KHR_workgroup_memory_explicit_layout"
								, h_cur)) {
						return ACLSPV_COMPILE_UNHANDLED;
					}
				}

				ae2f_ifezerr(var_native_type_id = aclty_mk_ptr(
							var_elm_type_id
							, (SpvStorageClass)storage_class
							, CTX)) {
					return ACLSPV_COMPILE_UNHANDLED;
				}

				ae2f_ifezerr(CTX->m_count.m_vars = util_emitx_variable(
							&CTX->m_section.m_vars
							, CTX->m_count.m_vars
							, var_native_type_id
							, var_id = aclctx_newid(CTX)
							, storage_class
							)) {
					return ACLSPV_COMPILE_UNHANDLED;
				}

				/** with explicit layout, every Block Workgroup variable in
				 * the entry point must be Aliased. */
				if(c_exlayout) {
					ae2f_ifezerr(CTX->m_count.m_decorate = aclutil_emitx_3(
								&CTX->m_section.m_decorate
								, CTX->m_count.m_decorate
								, SpvOpDecorate
								, var_id
								, SpvDecorationAliased)) {
						return ACLSPV_COMPILE_UNHANDLED;
					}
				}
			}

			break;

		case SpvStorageClassInput:
		case SpvStorageClassOutput:
			{
				aclspv_wrd_t location;
				struct aclattr_location_t LOC;
				aclspv_wrd_t bltin = SpvBuiltInMax;
				struct aclscan_wrd BLTIN;
				aclspv_wrd_t flat = 0;
				aclspv_wrd_t noperspective = 0;

				var_native_type_id = aclty_mk_ptr(
						var_elm_type_id
						, (SpvStorageClass)storage_class
						, CTX
						);

				LOC.m_ctx = CTX;
				LOC.m_location = 0xFFFFFFFF;
				clang_visitChildren(
						h_cur
						, s_attr_location
						, &LOC
						);
				location = LOC.m_location;

				BLTIN.m_ctx = CTX;
				BLTIN.m_value = bltin;
				clang_visitChildren(
						h_cur
						, s_attr_bltin
						, &BLTIN
						);
				bltin = BLTIN.m_value;

				clang_visitChildren(
						h_cur
						, s_attr_flat
						, &flat
						);

				clang_visitChildren(
						h_cur
						, s_attr_noperspective
						, &noperspective
						);

				if(location == 0xFFFFFFFF && bltin == SpvBuiltInMax)
					location = 0;


				ae2f_ifezerr(CTX->m_count.m_vars = util_emitx_variable(
							&CTX->m_section.m_vars
							, CTX->m_count.m_vars
							, var_native_type_id
							, var_id = aclctx_newid(CTX)
							, storage_class
							)) {
					return ACLSPV_COMPILE_UNHANDLED;
				}


				if(location != 0xFFFFFFFF) {
					ae2f_ifezerr(CTX->m_count.m_decorate = aclutil_emitx_4(
								&CTX->m_section.m_decorate
								, CTX->m_count.m_decorate
								, SpvOpDecorate
								, var_id
								, SpvDecorationLocation
								, location
								)) {
						return ACLSPV_COMPILE_UNHANDLED;
					}
				}

				if(bltin != SpvBuiltInMax) {
					ae2f_ifezerr(CTX->m_count.m_decorate = aclutil_emitx_4(
								&CTX->m_section.m_decorate
								, CTX->m_count.m_decorate
								, SpvOpDecorate
								, var_id
								, SpvDecorationBuiltIn
								, bltin
								)) {
						return ACLSPV_COMPILE_UNHANDLED;
					}
				}

				if(flat) {
					ae2f_ifezerr(CTX->m_count.m_decorate = aclutil_emitx_3(
								&CTX->m_section.m_decorate
								, CTX->m_count.m_decorate
								, SpvOpDecorate
								, var_id
								, SpvDecorationFlat
								)) {
						return ACLSPV_COMPILE_UNHANDLED;
					}
				}

				if(noperspective) {
					ae2f_ifezerr(CTX->m_count.m_decorate = aclutil_emitx_3(
								&CTX->m_section.m_decorate
								, CTX->m_count.m_decorate
								, SpvOpDecorate
								, var_id
								, SpvDecorationNoPerspective
								)) {
						return ACLSPV_COMPILE_UNHANDLED;
					}
				}
			}

			break;
	}
	*r_var_id		= var_id;
	*r_var_native_type_id	= var_native_type_id;

	return ACLSPV_COMPILE_OK;
}


/* ─────────────────────────────────────────────────────────────────────
 * stage 3 — add the variable to the OpEntryPoint interface list.
 *
 * the interface may only list Input/Output variables before SPIR-V 1.4;
 * from 1.4 on every global (except PushConstant) must be listed.
 * ───────────────────────────────────────────────────────────────────── */
static aclspv_compile_t s_arg_iface(
		struct aclemit_fndecl_entp_arg_data_vk* ae2f_restrict DAT,
		aclspv_wrd_t c_storage_class,
		aclspv_id_t c_var_id
		) {
	h_aclspv_ctx_t CTX = DAT->m_ctx;
	const aclspv_wrd_t storage_class = c_storage_class;
	const aclspv_id_t var_id = c_var_id;

	switch(storage_class) {
		case SpvStorageClassMax:
		default:
			ae2fpat_assertassume_strict(0 && "Storage Class Undefined && dead code");
			ae2f_unreachable();


		case SpvStorageClassPushConstant:
		case SpvStorageClassWorkgroup:
		case SpvStorageClassTaskPayloadWorkgroupEXT:
		case SpvStorageClassRayPayloadKHR:
		case SpvStorageClassIncomingRayPayloadKHR:
		case SpvStorageClassCallableDataKHR:
		case SpvStorageClassIncomingCallableDataKHR:
		case SpvStorageClassHitAttributeKHR:
		case SpvStorageClassShaderRecordBufferKHR:
		case SpvStorageClassStorageBuffer:
		case SpvStorageClassUniform:
		case SpvStorageClassUniformConstant:
			/** the OpEntryPoint interface may only list Input/Output
			 * variables (SPIR-V 1.3 and earlier). from 1.4 on, every
			 * global the entry point uses — PushConstant included — must
			 * be listed. */
			if(DAT->m_ctx->m_usrcfg.m_ver_spv < aclspv_ver_spv(1, 4))
				break;

			ae2f_fallthrough;
		case SpvStorageClassInput:
		case SpvStorageClassOutput:
			ae2f_ifnezerr_strict(s_aclmem_cgrow2(
						&CTX->m_section.m_entp
						, CTX->m_count.m_entp + 1
						, sizeof(aclspv_wrd_t)
						, ACLSPV_COMPILE_ALLOC_FAILED))
				return ACLSPV_COMPILE_ALLOC_FAILED;

			((aclspv_wrd_t* ae2f_restrict)CTX->m_section.m_entp.m_p)[CTX->m_count.m_entp++]
				= var_id;

			((aclspv_wrd_t* ae2f_restrict)CTX->m_section.m_entp.m_p)[DAT->m_idx_entp_buf_count]
				+= 0x10000;
	}
	return ACLSPV_COMPILE_OK;
}


/* ─────────────────────────────────────────────────────────────────────
 * stage 4 — bind the argument cursor to a register.
 *
 * the arg cursor resolves to its interface variable. m_id == var_id makes
 * the register id the OpVariable result id, so expressions can load/store
 * the entry-point argument. push-constant members get a member view over
 * the shared block instead (R1 packing view -> per-argument leaf).
 * ───────────────────────────────────────────────────────────────────── */
static aclspv_compile_t s_arg_reg(
		struct aclemit_fndecl_entp_arg_data_vk* ae2f_restrict DAT,
		CXCursor h_cur,
		aclspv_wrd_t c_storage_class,
		aclspv_id_t c_var_id,
		aclspv_id_t c_var_native_type_id,
		aclspv_id_t c_var_type_id,
		aclspv_id_t c_var_elm_type_id
		) {
	h_aclspv_ctx_t CTX = DAT->m_ctx;
	const aclspv_wrd_t storage_class = c_storage_class;
	const aclspv_id_t var_id = c_var_id;
	const aclspv_id_t var_native_type_id = c_var_native_type_id;
	const aclspv_id_t var_type_id = c_var_type_id;
	const aclspv_id_t var_elm_type_id = c_var_elm_type_id;

	switch(storage_class) {
		case SpvStorageClassMax:
		default:
			ae2fpat_assertassume_strict(0 && "Storage Class Undefined && dead code");
			ae2f_unreachable();

		case SpvStorageClassPushConstant:
		case SpvStorageClassStorageBuffer:
		case SpvStorageClassUniform:
		case SpvStorageClassUniformConstant:
		case SpvStorageClassWorkgroup:
		case SpvStorageClassTaskPayloadWorkgroupEXT:
		case SpvStorageClassRayPayloadKHR:
		case SpvStorageClassIncomingRayPayloadKHR:
		case SpvStorageClassCallableDataKHR:
		case SpvStorageClassIncomingCallableDataKHR:
		case SpvStorageClassHitAttributeKHR:
		case SpvStorageClassShaderRecordBufferKHR:
		case SpvStorageClassInput:
		case SpvStorageClassOutput:
			{
				aclcur_reg_t REGIN = aclcur_regvar_in();
				aclspv_id_t reg;
				aclcur_t* ae2f_restrict p_reg;

				REGIN.m_in.m_emit_reg = 0;
				REGIN.m_in.m_emit_load = s_argv_emit_load;
				REGIN.m_in.m_emit_load_explicit = s_argv_emit_load;

				ae2f_ifezerr(reg = aclcur_cfg_reg(
							h_cur
							, var_type_id
							, storage_class
							, &REGIN
							, CTX
							)) {
					return ACLSPV_COMPILE_UNHANDLED;
				}

				/** the register's ADDRESS is the OpVariable result id; its
				 * identity is the node's own (an address can be shared — see
				 * aclcur_box_t::m_id_addr). */
				ae2f_ifezerr(p_reg = aclcur_get_node(reg, CTX)) {
					return ACLSPV_COMPILE_UNHANDLED;
				}
				/** its value is that variable's ADDRESS: s_argv_emit_load
				 * copies the variable (or a view of it), it never loads data
				 * out of it. see ACLCUR_FLAG0_BOX_ADDR_VALUE. */
				aclcur_reg_box_addr_value_set(p_reg->m_id, var_id, CTX);

				/** the descriptor this object is bound to, for the alias a
				 * vectorising pass mints later. */
				{
					aclcur_t* p_box = aclcur_reg_boxnode(p_reg->m_id, CTX);

					if(p_box && p_box->m_class == ACLCUR_BOX) {
						p_box->m_d.m_box.m_bind_set = DAT->m_bind_set;
						p_box->m_d.m_box.m_bind_idx = DAT->m_bind_idx;
						p_box->m_d.m_box.m_idx_entp_cnt
							= DAT->m_idx_entp_buf_count;
					}
				}
				/** the OpVariable's storage type, when it differs from the
				 * register's logical var_type_id (wrapped-argument idiom):
				 * the pointer value is member 0's address, so keep the
				 * MEMBER view of member 0 over the variable — its chain is
				 * that address, its m_ty member 0's type. 0 for the
				 * Input/Output branch (no wrapper) and the push-constant
				 * branch above. */
				p_reg->m_d.m_reg.m_id_native = 0;

				if(var_native_type_id && var_native_type_id != var_type_id) {
					aclspv_id_t cst0, id_nat;
					aclty_t* ae2f_restrict p_elm
						= aclty_find(var_elm_type_id, CTX);
					/** only the Vulkan BLOCK wrapper has a member 0 to
					 * descend through; an opaque handle or descriptor array
					 * has none. */
					const aclty_t* ae2f_restrict p_mbr0
						= (p_elm && p_elm->m_class == ACLTY_STRUCT)
						? aclty_get_struct_mbr(p_elm, 0, CTX)
						: 0;

					if(p_mbr0) {
						ae2f_ifezerr(cst0 = aclutil_mk_constant_val_id(0, CTX)) {
							return ACLSPV_COMPILE_UNHANDLED;
						}

						/** ELEMENT step (not MEMBER) so this view is
						 * canonical with the subscript carve's member-0
						 * intermediate view: the same (parent, step, idx,
						 * ty) tuple, hence one node (see
						 * aclcur_reg_view's dedup). */
						/** the view's parent is the register, not the
						 * OpVariable: var_id is the register's ADDRESS (see
						 * aclcur_box_t::m_id_addr). */
						ae2f_ifezerr(id_nat = aclcur_reg_view(
									clang_getNullCursor()
									, reg
									, p_mbr0->m_info.m_struct_mbr.m_id_mbr
									, cst0
									, storage_class
									, ACLCUR_REGVIEW_STEP_ELEMENT
									, CTX
									)) {
							return ACLSPV_COMPILE_UNHANDLED;
						}

						/** aclcur_reg_view allocates: re-fetch by identity. */
						ae2f_ifezerr(p_reg = aclcur_get_node(reg, CTX)) {
							return ACLSPV_COMPILE_UNHANDLED;
						}
						p_reg->m_d.m_reg.m_id_native = id_nat;
					}
				}
			}
			break;
	}
	return ACLSPV_COMPILE_OK;
}


/** true when the argument's pointee is const-qualified: a read-only storage
 * buffer or storage image.
 *
 * libclang keeps an array parameter as an array type (it only decays in the
 * C AST), so the element type answers for `const T arg[]`; a pointer answers
 * through its pointee. `const` on the pointer itself is not the resource's
 * constness and is ignored.
 * */
static aclspv_bool_t s_arg_pointee_const(CXType c_ty) {
	if(c_ty.kind == CXType_Pointer)
		return (aclspv_bool_t)clang_isConstQualifiedType(
				clang_getPointeeType(c_ty));

	if(c_ty.kind == CXType_ConstantArray
			|| c_ty.kind == CXType_IncompleteArray
			|| c_ty.kind == CXType_VariableArray)
		return (aclspv_bool_t)clang_isConstQualifiedType(
				clang_getArrayElementType(c_ty));

	return 0;
}

/* ─────────────────────────────────────────────────────────────────────
 * one argument of an entry point.
 *
 * a parameter is not a parameter in aclang: a pointer parameter is a
 * global variable (plus its descriptor binding when it is bindable), and
 * an input/output pointer is an interface variable. a push-constant
 * pointer owns one PushConstant variable, whose block is the struct it
 * points to. the four stages above each walk the storage class once
 * instead of one switch carrying the whole pipeline.
 * ───────────────────────────────────────────────────────────────────── */
enum CXChildVisitResult aclemit_fndecl_entp_arg_vk(
		CXCursor h_cur,
		CXCursor h_parent,
		CXClientData ae2f_restrict h_data
		) {
	CXType PARAM_TY;
	struct aclemit_fndecl_entp_arg_data_vk* ae2f_restrict DAT = h_data;
	aclspv_compile_t RET;

	/** per-argument values, threaded through the four stages below */
	aclspv_wrd_t storage_class;
	aclspv_id_t var_type_id = 0;
	aclspv_id_t var_elm_type_id = 0;
	aclspv_id_t var_id = 0;
	aclspv_id_t var_native_type_id = 0;
	aclspv_bool_t c_nonwritable;
	struct aclattr_storage_class_t SCLASS;

#define CTX		DAT->m_ctx

	ae2f_ifezerr(CTX)		return CXChildVisit_Break;
	aclctx_err_check(CTX)	return CXChildVisit_Break;

	ae2f_ifnezerr_strict(h_cur.kind != CXCursor_ParmDecl) {
		return CXChildVisit_Continue;
	}

	PARAM_TY	= clang_getCursorType(h_cur);

	storage_class		= SpvStorageClassPushConstant;

	/** attribute: storage class.
	 *
	 * the marker may sit on the parameter or on a typedef that names the
	 * pointer, possibly several layers down — one traversal covers all of
	 * them, where visiting only `h_cur` missed a pointer spelled through a
	 * typedef. */
	SCLASS.m_ctx = CTX;
	SCLASS.m_storage = storage_class;
	aclattr_visit_all(
			h_cur
			, PARAM_TY
			, s_attr_storage_class
			, &SCLASS
			);
	storage_class = SCLASS.m_storage;

	/** the task payload is the mesh pipeline's own storage class: its
	 * `MeshShadingEXT` capability is declared at the mesh stage, so any other
	 * stage using it would emit a variable whose capability is missing. */
	if(storage_class == SpvStorageClassTaskPayloadWorkgroupEXT) {
		struct aclattr_execmodel_t MODEL;

		/** the parent of a parameter is its function: the same walk the
		 * entry-point emitter does reads its stage. */
		MODEL.m_ctx = CTX;
		MODEL.m_model = SpvExecutionModelMax;
		clang_visitChildren(h_parent, s_attr_execmodel, &MODEL);

		if(MODEL.m_model != SpvExecutionModelTaskEXT
				&& MODEL.m_model != SpvExecutionModelMeshEXT) {
			acldiag_reject_cursor_point(CTX, h_cur
					, ACLSPV_DIAG_CODE_MESH_PAYLOAD_STAGE_INVAL
					, "the task payload storage class is for the task and mesh stages"
					, (aclspv_wrd_t)(sizeof(
						"the task payload storage class is for the task and mesh stages") - 1u));
			return CXChildVisit_Break;
		}
	}

	c_nonwritable = (aclspv_bool_t)(
			(storage_class == SpvStorageClassStorageBuffer
			 || storage_class == SpvStorageClassUniformConstant)
			&& s_arg_pointee_const(PARAM_TY));

	RET = s_arg_ty(
			CTX, h_cur, PARAM_TY, storage_class
			, &var_type_id
			, &var_elm_type_id
			);

	if(!RET)
		RET = s_arg_var(
				DAT, h_cur, storage_class, var_elm_type_id
				, &var_id
				, &var_native_type_id
				);

	/** a QCOM marker on the parameter or its type becomes a decoration on the
	 * interface variable. the vendor extension is the caller's to declare.
	 * with the build not opting into QCOM the markers are not read at all. */
#if	__ACLSPV_SUPPORT_QCOM
	if(!RET) {
		const aclspv_wrd_t QCOM = aclattr_get_qcom_decor(
				h_cur, clang_getCursorType(h_cur));

		if(QCOM != ACLATTR_QCOM_NONE) {
			if(aclctx_vendor_require_cursor(DAT->m_ctx
						, (aclspv_wrd_t)ACLSPV_CTX_FLAG0_VENDOR_QCOM
						, h_cur)) {
				RET = ACLSPV_COMPILE_CONFIG;
			} else {
				const char* ae2f_restrict EXT
				= QCOM == (aclspv_wrd_t)SpvDecorationBlockMatchSamplerQCOM
				? "SPV_QCOM_image_processing2"
				: "SPV_QCOM_image_processing";

				unless(aclspv_chck_extension_from_ctx(DAT->m_ctx, EXT)) {
					acldiag_configcat_cursor(DAT->m_ctx, h_cur
							, ACLSPV_DIAG_CODE_NOIMPL_EXTENSION
							, "[args] the QCOM decoration needs "
							, EXT);
					RET = ACLSPV_COMPILE_CONFIG;
				} else {
					ae2f_ifezerr(DAT->m_ctx->m_count.m_decorate = aclutil_emitx_3(
									&DAT->m_ctx->m_section.m_decorate
									, DAT->m_ctx->m_count.m_decorate
									, SpvOpDecorate
									, var_id
									, QCOM))
						RET = ACLSPV_COMPILE_UNHANDLED;
				}
			}
		}
	}
#endif

	/** a const resource is read-only: declare it, so a vertex-stage storage
	 * buffer does not demand vertexPipelineStoresAndAtomics. an opaque handle
	 * is not a memory resource, so the decoration does not apply to it. */
	if(!RET && c_nonwritable) {
		aclty_t* ae2f_restrict p_elm = aclty_find(var_elm_type_id, DAT->m_ctx);
		aclspv_bool_t c_opaque = (aclspv_bool_t)(
				aclty_is_opaque_resource(var_elm_type_id, DAT->m_ctx)
				|| (p_elm && p_elm->m_class == ACLTY_ARR
					&& aclty_is_nopod(var_elm_type_id, DAT->m_ctx)));

		if(!c_opaque) {
			ae2f_ifezerr(DAT->m_ctx->m_count.m_decorate = aclutil_emitx_3(
						&DAT->m_ctx->m_section.m_decorate
						, DAT->m_ctx->m_count.m_decorate
						, SpvOpDecorate
						, var_id
						, SpvDecorationNonWritable))
				RET = ACLSPV_COMPILE_UNHANDLED;
		}
	}

	if(!RET)
		RET = s_arg_iface(
				DAT, storage_class
				, var_id
				);

	if(!RET)
		RET = s_arg_reg(
				DAT, h_cur, storage_class
				, var_id
				, var_native_type_id
				, var_type_id
				, var_elm_type_id
				);

	ae2f_ifnezerr(RET) {
		/** a source-level rejection, not an invariant: report it. */
		if(!DAT->m_ctx->m_err)
			_aclctx_err(DAT->m_ctx, RET);

		return CXChildVisit_Break;
	}

	return CXChildVisit_Continue;
}
