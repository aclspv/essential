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
#include <aclattr/wrkgroup.h>
#include <aclattr/execmode.h>

#include <stdio.h>
#include <string.h>

#include <aclctx/err.h>
#include <aclctx/id.h>
#include <aclctx/extension.h>
#include <aclctx/capability.h>

#include <aclcfg/ocl.h>
#include <aclcfg/ptr.h>
#include <acldiag/loc.h>

#include <aclcur/common.h>
#include <aclcur/reg.h>
#include <aclcur/reg/var.h>
#include <aclcur/store.h>
#include <aclcur/vtrack.h>

#include <aclutil/emitx.h>
#include <aclval.h>
#include <aclval/spec.h>

#include <util/log.h>
#include <aclscan/scan.h>

static enum CXChildVisitResult s_attr_bltin(
		CXCursor h_cur,
		ae2f_unused CXCursor h_parent,
		CXClientData ae2f_restrict h_data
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
			, "aclspv_bltin"
			, (aclspv_wrd_t)(sizeof("aclspv_bltin") - 1u)
			, &B->m_value) != ACLSCAN_OK) {
		clang_disposeString(TEXT);
		return CXChildVisit_Continue;
	}

	clang_disposeString(TEXT);
	return CXChildVisit_Break;
}

aclspv_bool_t aclemit_fndecl_entp_builtin_ocl(
		CXCursor		c_param,
		aclspv_wrd_t* ae2f_restrict	c_builtin,
		h_aclspv_ctx_t		h_ctx
		) {
	aclspv_wrd_t storage_class = (aclspv_wrd_t)SpvStorageClassMax;
	aclspv_wrd_t builtin = (aclspv_wrd_t)SpvBuiltInMax;
	struct aclattr_storage_class_t SCLASS;
	struct aclscan_wrd BLTIN;

	if(c_param.kind != CXCursor_ParmDecl)
		return 0;

	SCLASS.m_ctx = h_ctx;
	SCLASS.m_storage = storage_class;
	clang_visitChildren(c_param, s_attr_storage_class, &SCLASS);
	storage_class = SCLASS.m_storage;
	BLTIN.m_ctx = h_ctx;
	BLTIN.m_value = builtin;
	clang_visitChildren(c_param, s_attr_bltin, &BLTIN);
	builtin = BLTIN.m_value;

	if(builtin == (aclspv_wrd_t)SpvBuiltInMax)
		return 0;

	if(storage_class == (aclspv_wrd_t)SpvStorageClassOutput) {
		err_puts("an OpenCL Kernel built-in must be Input, not Output");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 0;
	}

	if(storage_class != (aclspv_wrd_t)SpvStorageClassInput) {
		err_puts("an OpenCL Kernel built-in needs aclspv_storage_class(1)");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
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

	for(i = h_ctx->m_ocl_builtin.m_num; i --> 0; ) {
		if(h_ctx->m_ocl_builtin.m_ent[i].m_builtin == c_builtin)
			return h_ctx->m_ocl_builtin.m_ent[i].m_var;
	}

	return 0;
}

/** WorkgroupSize is a CONSTANT built-in: build the vec3<size_t> from the
 * entry point's explicit LocalSize and decorate the composite. it is not a
 * module-scope variable and never enters OpEntryPoint's interface. */
static aclspv_id_t s_workgroup_size_const_ocl(
		CXCursor		c_param,
		h_aclspv_ctx_t		h_ctx
		) {
	aclspv_id_t id = aclemit_fndecl_entp_builtin_find_ocl(
			(aclspv_wrd_t)SpvBuiltInWorkgroupSize, h_ctx);
	CXCursor fn = clang_getCursorSemanticParent(c_param);
	struct aclattr_wrkgroup_prm xyz;
	aclspv_id_t sz;
	aclspv_id_t vec_ty;
	aclspv_id_t c[3];
	aclty_t* ae2f_restrict p_ty;
	aclspv_bool_t c_spec = 0;
	aclspv_wrd_t i;

	if(id)
		return id;

	if(h_ctx->m_ocl_builtin.m_num >= (aclspv_wrd_t)ACLSPV_OCL_BUILTIN_MAX) {
		err_puts("too many distinct OpenCL built-ins");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 0;
	}

	if(clang_Cursor_isNull(fn))
		fn = clang_getCursorLexicalParent(c_param);

	memset(&xyz, 0, sizeof(xyz));
	xyz.m_ctx = h_ctx;
	clang_visitChildren(fn, aclattr_wrkgroup, &xyz);

	if(!xyz.m_flag_specid && !xyz.m_0 && !xyz.m_1 && !xyz.m_2) {
		/** an `aclspv_execmode3(17, ...)` LocalSize is the other place the
		 * entry point may state its workgroup size.  The explicit
		 * `aclspv_wrkgroup_size` wins when both are present. */
		struct aclattr_execmode_localsize_t LS;

		memset(&LS, 0, sizeof(LS));
		clang_visitChildren(fn, aclattr_execmode_localsize, &LS);

		if(!LS.m_found) {
			static const char MSG[] =
				"WorkgroupSize needs an explicit workgroup size";
			static const char FIXTEXT[] =
				"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n";
			aclspv_diag_edit_seed_t EDIT;

			if(acldiag_edit_insert_cursor(fn, FIXTEXT
						, (aclspv_wrd_t)(sizeof(FIXTEXT) - 1u), &EDIT)) {
				acldiag_reject_cursor_point(h_ctx, fn
						, ACLSPV_DIAG_CODE_WORKGROUP_SIZE_MISSING
						, MSG, (aclspv_wrd_t)(sizeof(MSG) - 1u));
			} else {
				(void)acldiag_reject_cursor_fix(h_ctx, fn
						, ACLSPV_DIAG_CODE_WORKGROUP_SIZE_MISSING
						, MSG, (aclspv_wrd_t)(sizeof(MSG) - 1u)
						, ACLSPV_DIAG_FIX_INSERT_ANNOTATION
						, &EDIT, 1);
			}

			return 0;
		}

		xyz.m_0 = LS.m_0;
		xyz.m_1 = LS.m_1;
		xyz.m_2 = LS.m_2;
		xyz.m_flag_specid = LS.m_flag_specid;
	}

	sz = aclty_mk_default(
			h_ctx->m_usrcfg.m_mdl_addr == (aclspv_wrd_t)SpvAddressingModelPhysical32
				? ACLSPV_ID_U32
				: ACLSPV_ID_U64
			, h_ctx);

	if(!sz)
		return 0;

	vec_ty = aclty_mk_by_cursor_default(
			c_param
			, clang_getCursorType(c_param)
			, h_ctx);

	if(!vec_ty)
		return 0;

	p_ty = aclty_find(vec_ty, h_ctx);

	if(!p_ty || p_ty->m_class != ACLTY_VEC
			|| p_ty->m_info.m_vec.m_num != 3
			|| p_ty->m_info.m_vec.m_type != sz) {
		err_puts("WorkgroupSize must be a vec3<size_t> value");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 0;
	}

	for(i = 0; i < 3; ++i) {
		const aclspv_wrd_t V = i == 0 ? xyz.m_0
			: i == 1 ? xyz.m_1 : xyz.m_2;

		if(xyz.m_flag_specid & (1u << i)) {
			aclval_spec_t nd = aclval_get_spec(h_ctx, (aclspv_wrd_t)V);

			c_spec = 1;

			if(nd.m_val) {
				if(nd.m_ty != sz) {
					err_puts("a WorkgroupSize spec constant must be size_t");
					_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
					return 0;
				}

				c[i] = nd.m_val;
			} else {
				aclval_spec_t made = aclval_cfg_spec_by_enum(
						(aclspv_wrd_t)V
						, (aclspv_wrd2_t)1
						, h_ctx
						, (enum ACLSPV_ID_)sz);

				if(!made.m_val)
					return 0;

				c[i] = made.m_val;
			}
		} else {
			c[i] = aclval_cfg_by_enum(
					(aclspv_wrd2_t)V
					, h_ctx
					, (enum ACLSPV_ID_)sz);

			if(!c[i])
				return 0;
		}
	}

	id = aclctx_newid(h_ctx);

	ae2f_ifezerr(h_ctx->m_count.m_types = aclutil_emitx_6(
				&h_ctx->m_section.m_types
				, h_ctx->m_count.m_types
				, c_spec ? (aclspv_wrd_t)SpvOpSpecConstantComposite
					: (aclspv_wrd_t)SpvOpConstantComposite
				, vec_ty
				, id
				, c[0], c[1], c[2]))
		return 0;

	ae2f_ifezerr(h_ctx->m_count.m_decorate = aclutil_emitx_4(
				&h_ctx->m_section.m_decorate
				, h_ctx->m_count.m_decorate
				, SpvOpDecorate
				, id
				, SpvDecorationBuiltIn
				, SpvBuiltInWorkgroupSize))
		return 0;

	h_ctx->m_ocl_builtin.m_ent[h_ctx->m_ocl_builtin.m_num].m_builtin
		= (aclspv_wrd_t)SpvBuiltInWorkgroupSize;
	h_ctx->m_ocl_builtin.m_ent[h_ctx->m_ocl_builtin.m_num].m_var = id;
	++h_ctx->m_ocl_builtin.m_num;

	return id;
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

	if((c_builtin == (aclspv_wrd_t)SpvBuiltInEnqueuedWorkgroupSize
				|| (c_builtin >= (aclspv_wrd_t)SpvBuiltInSubgroupSize
					&& c_builtin
						<= (aclspv_wrd_t)SpvBuiltInSubgroupLocalInvocationId))
			&& !aclcfg_ocl_at_least(h_ctx, 2, 0)) {
		err_puts("this OpenCL built-in needs OpenCL 2.0");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 0;
	}

	if(c_builtin == (aclspv_wrd_t)SpvBuiltInWorkgroupSize)
		return s_workgroup_size_const_ocl(c_param, h_ctx);


	if(h_ctx->m_ocl_builtin.m_num >= (aclspv_wrd_t)ACLSPV_OCL_BUILTIN_MAX) {
		err_puts("too many distinct OpenCL built-ins");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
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
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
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

/** explicit-read hook of a built-in parameter: a plain read resolves to the
 * Input variable id directly (see s_load_without_phi); this hook only runs
 * for an explicit (volatile) read and copies that address. */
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
				, aclcur_reg_box_addr(p_reg->m_id, h_ctx)))
		return ACLSPV_COMPILE_ALLOC_FAILED;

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
				_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
				return CXChildVisit_Break;
			}

			ae2f_ifezerr(ty = aclty_mk_by_cursor_default(
						h_cur
						, clang_getCursorType(h_cur)
						, CTX))
				return CXChildVisit_Break;

			/** WorkgroupSize is a value built-in: seed a normal by-value
			 * register with the constant. a later write or address-of uses
			 * the ordinary Function variable path. */
			if(c_builtin == (aclspv_wrd_t)SpvBuiltInWorkgroupSize) {
				const aclcur_reg_t REGIN_W = aclcur_regvar_in();
				aclty_t* ae2f_restrict p_ty_w = aclty_find(ty, CTX);
				aclspv_id_t id_var;

				if(!p_ty_w || p_ty_w->m_class != ACLTY_VEC) {
					err_puts("WorkgroupSize must be a vec3<size_t> value");
					_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
					return CXChildVisit_Break;
				}

				ae2f_ifezerr(id_var = aclcur_cfg_reg(
							h_cur
							, ty
							, SpvStorageClassFunction
							, &REGIN_W
							, CTX))
					return CXChildVisit_Break;

				ae2f_ifezerr(aclcur_store_reg(id_var, c_var, CTX))
					return CXChildVisit_Break;

				return CXChildVisit_Continue;
			}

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

			aclcur_reg_box_addr_value_set(id_breg, c_var, CTX);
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
		storage_class = (aclspv_wrd_t)p_ty->m_info.m_ptr.m_storage;

		if(storage_class != SpvStorageClassCrossWorkgroup
				&& storage_class != SpvStorageClassWorkgroup
				&& storage_class != SpvStorageClassUniformConstant) {
			err_prefix(0);
			err_puts("a Kernel pointer argument must be CrossWorkgroup, "
					"Workgroup or UniformConstant (spell "
					"aclspv_storage_class)\n");
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
			return CXChildVisit_Break;
		}

		/** the physical pointer types carry ArrayStride, and the pointer
		 * arguments are values the body may pass around: request the same
		 * variable-pointers form the normal-function parameter path uses. */
		ae2f_ifezerr(aclctx_add_extension_by_flag_cursor(
					CTX, "SPV_KHR_variable_pointers", h_cur))
			return CXChildVisit_Break;

		ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
					CTX, SpvCapabilityVariablePointersStorageBuffer, h_cur))
			return CXChildVisit_Break;
	}
	else if(p_ty && p_ty->m_class == ACLTY_UNTYPED_PTR) {
		err_puts("an untyped pointer is not an OpenCL Kernel argument");
		_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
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

	aclcur_reg_box_addr_set(id_reg, id_parm, CTX);
	p_reg->m_val = id_parm;
	p_reg->m_flag0 |= aclcur_flag0(ACLCUR_FLAG0_VALUE);

	/** the object this register projects is a PARAMETER, not a variable:
	 * one kind, so the VAR claim it was created with is replaced rather than
	 * shadowed by a second flag. */
	aclcur_reg_box_reclass(p_reg->m_id, ACLCUR_BOX_KIND_PARAM, CTX);

	/** the value is tracked through the register's tracker, like every other
	 * register's: the register node carries no cache of its own. */
	{
		acltrl_t L = {0, };

		aclcur_reg_memo_track(id_reg, id_parm, L, 0, CTX);
	}

	/** a pointer into storage this function does not own, or an opaque handle,
	 * is the parameter value itself — UNLESS the addressing model allows a
	 * Function variable to hold that pointer (see aclcfg_ptr_in_var_ok): then
	 * it takes the ordinary variable route, so a feature can read the pointer
	 * back from the variable. a by-value scalar / vector / struct is a live
	 * object in this function either way. */
	if(c_opaque_value
			|| (storage_class != SpvStorageClassFunction
				&& !(p_ty && p_ty->m_class == ACLTY_PTR
					&& aclcfg_ptr_in_var_ok(
						(enum SpvStorageClass_)storage_class, CTX)))) {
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
