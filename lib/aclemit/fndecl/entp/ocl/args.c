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

#include <aclty.h>
#include <aclty/fn/arg.h>

#include <aclattr/storage_class.h>

#include <stdio.h>
#include <string.h>

#include <aclctx/err.h>
#include <aclctx/id.h>
#include <aclctx/extension.h>
#include <aclctx/capability.h>

#include <aclcur/common.h>
#include <aclcur/reg.h>
#include <aclcur/reg/var.h>
#include <aclcur/store.h>

#include <aclutil/emitx.h>

#include <util/log.h>

static enum CXChildVisitResult s_attr_bltin(
		CXCursor h_cur,
		ae2f_unused CXCursor h_parent,
		CXClientData ae2f_restrict h_data
		) {
	CXString TEXT;
	enum CXChildVisitResult RES = CXChildVisit_Break;
	const char* NEEDLE;
	unsigned BLTIN;

	unless(h_cur.kind == CXCursor_AnnotateAttr)
		return CXChildVisit_Recurse;

	TEXT = clang_getCursorSpelling(h_cur);

	unless(NEEDLE = strstr(TEXT.data, "aclspv_bltin")) {
		RES = CXChildVisit_Continue;
		goto LBL_FINI;
	}

	sscanf(NEEDLE, "aclspv_bltin ( %u )", &BLTIN);

	*((aclspv_wrd_t* ae2f_restrict)h_data) = (aclspv_wrd_t)BLTIN;

LBL_FINI:
	clang_disposeString(TEXT);
	return RES;
}

aclspv_bool_t aclemit_fndecl_entp_builtin_ocl(
		CXCursor		c_param,
		aclspv_wrd_t* ae2f_restrict	c_builtin,
		h_aclspv_ctx_t		h_ctx
		) {
	aclspv_wrd_t storage_class = (aclspv_wrd_t)SpvStorageClassMax;
	aclspv_wrd_t builtin = (aclspv_wrd_t)SpvBuiltInMax;

	if(c_param.kind != CXCursor_ParmDecl)
		return 0;

	clang_visitChildren(c_param, s_attr_storage_class, &storage_class);
	clang_visitChildren(c_param, s_attr_bltin, &builtin);

	if(builtin == (aclspv_wrd_t)SpvBuiltInMax)
		return 0;

	if(storage_class == (aclspv_wrd_t)SpvStorageClassOutput) {
		err_puts("an OpenCL Kernel built-in must be Input, not Output");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_ARGS);
		return 0;
	}

	if(storage_class != (aclspv_wrd_t)SpvStorageClassInput) {
		err_puts("an OpenCL Kernel built-in needs aclspv_storage_class(1)");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_ARGS);
		return 0;
	}

	*c_builtin = builtin;
	return 1;
}

aclspv_id_t aclemit_fndecl_entp_builtin_find_ocl(
		aclspv_wrd_t		c_builtin,
		const h_aclspv_ctx_t	h_ctx
		) {
	aclspv_wrd_t i;

	for(i = 0; i < h_ctx->m_ocl_builtin.m_num; ++i) {
		if(h_ctx->m_ocl_builtin.m_ent[i].m_builtin == c_builtin)
			return h_ctx->m_ocl_builtin.m_ent[i].m_var;
	}

	return 0;
}

aclspv_id_t aclemit_fndecl_entp_builtin_var_ocl(
		CXCursor		c_param,
		aclspv_wrd_t		c_builtin,
		h_aclspv_ctx_t		h_ctx
		) {
	aclspv_id_t id = aclemit_fndecl_entp_builtin_find_ocl(c_builtin, h_ctx);
	aclspv_id_t ty;
	aclspv_id_t var;
	aclty_t* ae2f_restrict p_ty;

	if(id)
		return id;

	if(h_ctx->m_ocl_builtin.m_num >= (aclspv_wrd_t)ACLSPV_OCL_BUILTIN_MAX) {
		err_puts("too many distinct OpenCL built-ins");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_ARGS);
		return 0;
	}

	ty = aclty_mk_by_cursor_default(
			c_param
			, clang_getCursorType(c_param)
			, h_ctx);

	if(!ty)
		return 0;

	p_ty = aclty_find(ty, h_ctx);

	if(!p_ty || p_ty->m_class != ACLTY_PTR
			|| p_ty->m_info.m_ptr.m_storage != SpvStorageClassInput) {
		err_puts("an OpenCL built-in must be an Input pointer");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_ARGS);
		return 0;
	}

	var = aclctx_newid(h_ctx);

	ae2f_ifezerr(h_ctx->m_count.m_vars = aclutil_emitx_4(
				&h_ctx->m_section.m_vars
				, h_ctx->m_count.m_vars
				, SpvOpVariable
				, ty
				, var
				, SpvStorageClassInput))
		return 0;

	ae2f_ifezerr(h_ctx->m_count.m_decorate = aclutil_emitx_4(
				&h_ctx->m_section.m_decorate
				, h_ctx->m_count.m_decorate
				, SpvOpDecorate
				, var
				, SpvDecorationBuiltIn
				, c_builtin))
		return 0;

	h_ctx->m_ocl_builtin.m_ent[h_ctx->m_ocl_builtin.m_num].m_builtin = c_builtin;
	h_ctx->m_ocl_builtin.m_ent[h_ctx->m_ocl_builtin.m_num].m_var = var;
	++h_ctx->m_ocl_builtin.m_num;

	return var;
}

/** a built-in parameter is a pointer VALUE already: copy the Input variable
 * address into the parameter register. */
static aclspv_compile_t s_builtin_load(aclspv_id_t c_id, h_aclspv_ctx_t h_ctx) {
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

	ae2f_ifezerr(h_ctx->m_count.m_fnimpl = aclutil_emitx_4(
				&h_ctx->m_section.m_fnimpl
				, h_ctx->m_count.m_fnimpl
				, SpvOpCopyObject
				, aclty_type_id(p_reg->m_ty, h_ctx)
				, c_id
				, p_reg->m_d.m_reg.m_id_addr))
		return ACLSPV_COMPILE_ALLOC_FAILED_CURSOR;

	return ACLSPV_COMPILE_OK;
}

/** a Kernel argument is an OpFunctionParameter, not a module-scope variable.
 *
 * allowed pointer storage classes are CrossWorkgroup, Workgroup and
 * UniformConstant. a pointer without an `aclspv_storage_class` annotation is
 * still Function here, and is refused rather than silently treated as a
 * kernel pointer.
 * */
enum CXChildVisitResult aclemit_fndecl_entp_arg_ocl(
		CXCursor h_cur,
		ae2f_unused CXCursor h_parent,
		CXClientData ae2f_restrict h_data
		) {
	struct aclemit_fndecl_entp_arg_data_ocl* ae2f_restrict DAT = h_data;
	h_aclspv_ctx_t CTX = DAT->m_ctx;
	aclty_t* ae2f_restrict p_fn;
	aclty_t* ae2f_restrict p_arg;
	aclty_t* ae2f_restrict p_ty;
	aclspv_id_t prm_id;
	aclspv_id_t id_parm;
	aclspv_id_t id_reg;
	aclcur_t* ae2f_restrict p_reg;
	aclspv_wrd_t storage_class = SpvStorageClassFunction;
	aclspv_bool_t c_opaque_value;

	if(h_cur.kind != CXCursor_ParmDecl)
		return CXChildVisit_Continue;

	{
		aclspv_wrd_t c_builtin;

		if(aclemit_fndecl_entp_builtin_ocl(h_cur, &c_builtin, CTX)) {
			aclspv_id_t c_var = aclemit_fndecl_entp_builtin_find_ocl(
					c_builtin, CTX);
			aclspv_id_t ty;
			aclspv_id_t id_breg;
			aclcur_reg_t REGIN = aclcur_regvar_in();
			aclcur_t* ae2f_restrict p_breg;

			if(!c_var) {
				err_puts("the OpenCL built-in variable was not prepared");
				_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED_ARGS);
				return CXChildVisit_Break;
			}

			ae2f_ifezerr(ty = aclty_mk_by_cursor_default(
						h_cur
						, clang_getCursorType(h_cur)
						, CTX))
				return CXChildVisit_Break;

			REGIN.m_in.m_emit_reg = 0;
			REGIN.m_in.m_emit_load = s_builtin_load;
			REGIN.m_in.m_emit_load_explicit = s_builtin_load;

			ae2f_ifezerr(id_breg = aclcur_cfg_reg(
						h_cur
						, ty
						, SpvStorageClassInput
						, &REGIN
						, CTX))
				return CXChildVisit_Break;

			ae2f_ifezerr(p_breg = aclcur_get_node(id_breg, CTX))
				return CXChildVisit_Break;

			p_breg->m_d.m_reg.m_id_addr = c_var;
			p_breg->m_flag0 |= aclcur_flag0_reg(ACLCUR_FLAG0_REG_ADDRESS);
			p_breg->m_d.m_reg.m_id_native = 0;

			return CXChildVisit_Continue;
		}

		aclctx_err_check(CTX)
			return CXChildVisit_Break;
	}

	ae2f_ifezerr(p_fn = aclty_find(DAT->m_fn_ty, CTX))
		return CXChildVisit_Break;

	ae2f_ifezerr(p_arg = aclty_get_fn_arg(p_fn, DAT->m_idx, CTX))
		return CXChildVisit_Break;

	prm_id = p_arg->m_info.m_fn_arg.m_prm_id;
	p_ty = aclty_find(prm_id, CTX);

	c_opaque_value = aclty_is_opaque_resource(prm_id, CTX);

	if(p_ty && p_ty->m_class == ACLTY_ARR
			&& aclty_is_nopod(prm_id, CTX))
		c_opaque_value = 1;

	if(p_ty && p_ty->m_class == ACLTY_PTR) {
		storage_class = p_ty->m_info.m_ptr.m_storage;

		if(storage_class != SpvStorageClassCrossWorkgroup
				&& storage_class != SpvStorageClassWorkgroup
				&& storage_class != SpvStorageClassUniformConstant) {
			err_prefix(0);
			err_puts("a Kernel pointer argument must be CrossWorkgroup, "
					"Workgroup or UniformConstant (spell "
					"aclspv_storage_class)\n");
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED_ARGS);
			return CXChildVisit_Break;
		}

		/** the physical pointer types carry ArrayStride, and the pointer
		 * arguments are values the body may pass around: request the same
		 * variable-pointers form the normal-function parameter path uses. */
		ae2f_ifezerr(aclctx_add_extension_by_flag(
					CTX, "SPV_KHR_variable_pointers"))
			return CXChildVisit_Break;

		ae2f_ifezerr(aclctx_add_capability_by_flag(
					CTX, SpvCapabilityVariablePointersStorageBuffer))
			return CXChildVisit_Break;
	}
	else if(p_ty && p_ty->m_class == ACLTY_UNTYPED_PTR) {
		err_puts("an untyped pointer is not an OpenCL Kernel argument");
		_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED_ARGS);
		return CXChildVisit_Break;
	}

	ae2f_ifezerr(id_parm = aclctx_newid(CTX))
		return CXChildVisit_Break;

	ae2f_ifezerr(CTX->m_count.m_fndef = aclutil_emitx_3(
				&CTX->m_section.m_fndef
				, CTX->m_count.m_fndef
				, SpvOpFunctionParameter
				, aclty_type_id(prm_id, CTX)
				, id_parm))
		return CXChildVisit_Break;

	ae2f_ifezerr(id_reg = aclcur_cfg_reg(
				clang_getNullCursor()
				, prm_id
				, storage_class
				, 0
				, CTX))
		return CXChildVisit_Break;

	ae2f_ifezerr(p_reg = aclcur_get_node(id_reg, CTX))
		return CXChildVisit_Break;

	p_reg->m_d.m_reg.m_id_addr = id_parm;
	p_reg->m_val = id_parm;
	p_reg->m_flag0 |= aclcur_flag0(ACLCUR_FLAG0_VALUE)
		| aclcur_flag0_reg(ACLCUR_FLAG0_REG_PARAM);
	p_reg->m_flag0 &= (aclspv_wrd_t)~aclcur_flag0_reg(ACLCUR_FLAG0_REG_VAR);

	/** a pointer into storage this function does not own, or an opaque handle,
	 * is the parameter value itself. a by-value scalar / vector / struct is a
	 * live object in this function: give it Function storage and seed it from
	 * the parameter. */
	if(c_opaque_value || storage_class != SpvStorageClassFunction) {
		p_reg->m_cur = h_cur;
	} else {
		const aclcur_reg_t REGIN = aclcur_regvar_in();
		aclspv_id_t id_var;

		ae2f_ifezerr(id_var = aclcur_cfg_reg(
					h_cur
					, prm_id
					, SpvStorageClassFunction
					, &REGIN
					, CTX))
			return CXChildVisit_Break;

		ae2f_ifezerr(aclcur_store_reg(id_var, id_parm, CTX))
			return CXChildVisit_Break;
	}

	++DAT->m_idx;

	return CXChildVisit_Continue;
}
