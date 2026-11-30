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

	aclctx_err_check(CTX)
		return CXChildVisit_Break;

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
