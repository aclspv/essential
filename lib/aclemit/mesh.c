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

#include "./mesh.h"

#include <aclctx/err.h>
#include <aclctx/capability.h>
#include <aclctx/extension.h>

#include <aclcur/common.h>
#include <aclcur/op.h>
#include <aclcur/reg.h>

#include <aclexpr.h>
#include <aclty.h>
#include <aclty/default.h>

#include <aclutil/builtin.h>
#include <aclutil/emitx.h>
#include <acldiag/loc.h>

#include <string.h>

/** the one builtin this family lowers. matched by PREFIX, like every lowered
 * name: a suffix names the user's shape. */
static const char S_EMIT[] = "aclspv_emit_mesh_tasks";

aclspv_bool_t aclemit_mesh_is_emit(CXCursor c_cur) {
	CXString	SPL;
	aclspv_bool_t	RET;

	unless((aclspv_cxcurkind_t)clang_getCursorKind(c_cur) == CXCursor_CallExpr)
		return 0;

	SPL = clang_getCursorSpelling(c_cur);
	RET = (aclspv_bool_t)aclutil_is_builtin_prefixed(
			(const char*)SPL.data, S_EMIT);
	clang_disposeString(SPL);

	return RET;
}

/** one count operand: evaluated AT u32, since `OpEmitMeshTasksEXT` takes a
 * 32-bit unsigned int scalar.
 *
 * the evaluator converts the argument, so a shader may write a literal
 * (`1`) or a signed expression and still get the u32 the instruction wants. */
static aclspv_bool_t s_count(
		const CXCursor			c_arg,
		aclty_id_t			c_ty_u32,
		aclspv_id_t* ae2f_restrict	r_id,
		h_aclspv_ctx_t			h_ctx
		) {
	acltrl_t	lit;
	aclspv_id_t	id = 0;

	ae2f_ifnezerr_strict(clang_Cursor_isNull(c_arg)) {
		err_puts("[aclemit::mesh] a group count argument is missing");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	switch(aclexpr_eval(&id, c_ty_u32, c_arg, &lit, h_ctx)) {
		default:
		case ACLEXPR_RET_FAILURE:
		case ACLEXPR_RET_NOT_THE_CASE:
			err_puts("[aclemit::mesh] a group count did not evaluate to a u32");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
			return 1;

		case ACLEXPR_RET_SUCCESS:
		case ACLEXPR_RET_SUCCESS_CONSTANT:
		case ACLEXPR_RET_SUCCESS_LITERAL:
			break;
	}

	ae2f_ifnezerr_strict(!id) {
		err_puts("[aclemit::mesh] a group count has no value");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	*r_id = id;
	return 0;
}

/** the optional payload operand: a `TaskPayloadWorkgroupEXT` variable.
 *
 * the instruction takes the OpVariable ITSELF, not a copy of it, so the
 * pointer value the argument evaluates to is followed back to the variable
 * that owns it (`aclcur_value_var`) and its storage class is checked. */
static aclspv_bool_t s_payload(
		const CXCursor			c_arg,
		aclspv_id_t* ae2f_restrict	r_id,
		h_aclspv_ctx_t			h_ctx
		) {
	aclspv_id_t		id = 0;
	aclty_id_t		ty = 0;
	aclty_t* ae2f_restrict	p_ty;
	aclspv_id_t		var;

	ae2f_ifnezerr_strict(clang_Cursor_isNull(c_arg)) {
		err_puts("[aclemit::mesh] the payload argument is missing");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	switch(aclspv_get_expr2(&id, &ty, c_arg, 0, h_ctx)) {
		default:
		case ACLEXPR_RET_FAILURE:
		case ACLEXPR_RET_NOT_THE_CASE:
			err_puts("[aclemit::mesh] the payload operand did not evaluate");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
			return 1;

		case ACLEXPR_RET_SUCCESS:
		case ACLEXPR_RET_SUCCESS_CONSTANT:
		case ACLEXPR_RET_SUCCESS_LITERAL:
			break;
	}

	ae2f_ifezerr_strict((p_ty = aclty_find(ty, h_ctx)) != 0) {
		err_puts("[aclemit::mesh] the payload operand has no type");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	unless(p_ty->m_class == ACLTY_PTR
			&& p_ty->m_info.m_ptr.m_storage
				== (aclspv_wrd_t)SpvStorageClassTaskPayloadWorkgroupEXT) {
		err_puts("[aclemit::mesh] the payload operand is not a TaskPayloadWorkgroupEXT pointer");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	ae2f_ifezerr_strict(var = aclcur_value_var(id, h_ctx)) {
		err_puts("[aclemit::mesh] the payload operand is not a TaskPayloadWorkgroupEXT variable");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	/** `aclcur_value_var` names the register; the instruction takes the
	 * OpVariable the register's object owns — its ADDRESS. */
	var = aclcur_reg_box_addr(var, h_ctx);

	ae2f_ifezerr_strict(var) {
		err_puts("[aclemit::mesh] the payload operand owns no OpVariable");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	*r_id = var;
	return 0;
}

aclspv_bool_t aclemit_mesh_emit(CXCursor c_cur, h_aclspv_ctx_t h_ctx) {
	aclspv_wrd_t	c_narg;
	aclty_id_t	ty_u32;
	aclspv_id_t	os[4] = { 0, 0, 0, 0 };
	aclspv_wrd_t	nops;
	int		narg;

	ae2f_ifezerr(h_ctx) return 1;

	unless(aclemit_mesh_is_emit(c_cur)) {
		err_puts("[aclemit::mesh] not an emit-mesh-tasks call");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	/** `OpEmitMeshTasksEXT` is declared for the TaskEXT stage only: a call
	 * in an entry point that names another model would emit a module the
	 * validator refuses. a plain helper carries no model (MAX) — the
	 * validator's call-graph check decides a helper's stage, not this. */
	if(h_ctx->m_exec_model != (aclspv_wrd_t)SpvExecutionModelMax
			&& h_ctx->m_exec_model != (aclspv_wrd_t)SpvExecutionModelTaskEXT) {
		acldiag_reject_cursor_point(h_ctx, c_cur
				, ACLSPV_DIAG_CODE_MESH_EMIT_STAGE_INVAL
				, "aclspv_emit_mesh_tasks is for the TaskEXT stage only"
				, (aclspv_wrd_t)(sizeof(
					"aclspv_emit_mesh_tasks is for the TaskEXT stage only") - 1u));
		return 1;
	}

	/** the instruction's capability and extension are the stage's: the task
	 * entry point already declared them, but a call site it is the one that
	 * needs the instruction, so it states them itself, on first use. */
	ae2f_ifezerr(aclctx_add_extension_by_flag_cursor(
				h_ctx, "SPV_EXT_mesh_shader", c_cur))
		return 1;

	ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
				h_ctx, SpvCapabilityMeshShadingEXT, c_cur))
		return 1;

	narg = clang_Cursor_getNumArguments(c_cur);

	unless(narg == 3 || narg == 4) {
		err_prefix();
		err_call((void), fprintf(stderr
					, "[aclemit::mesh] %s takes 3 or 4 arguments\n"
					, S_EMIT));
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	c_narg = (aclspv_wrd_t)narg;

	ae2f_ifezerr_strict(ty_u32 = aclty_mk_default(ACLSPV_ID_U32, h_ctx)) {
		err_puts("[aclemit::mesh] the u32 type could not be made");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	{
		aclspv_wrd_t i;

		for(i = 0; i < (aclspv_wrd_t)3; ++i)
			if(s_count(clang_Cursor_getArgument(c_cur, (unsigned)i)
						, ty_u32, &os[i], h_ctx))
				return 1;
	}

	nops = 3;

	if(c_narg == (aclspv_wrd_t)4) {
		if(s_payload(clang_Cursor_getArgument(c_cur, 3)
					, &os[3], h_ctx))
			return 1;

		nops = 4;
	}

	/** OpEmitMeshTasksEXT: no Result Type, no Result. the three counts are
	 * referenced so their producing instructions stay; the payload is the
	 * OpVariable itself. never deduplicated: the instruction is an effect. */
	ae2f_ifezerr(aclcur_cfg_emitmesh(
				os[0], os[1], os[2]
				, nops == (aclspv_wrd_t)4 ? os[3] : (aclspv_id_t)0
				, h_ctx))
		return 1;

	return 0;
}
