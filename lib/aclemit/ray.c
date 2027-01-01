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

#include "./ray.h"

#include <aclctx/err.h>
#include <aclctx/capability.h>
#include <aclctx/extension.h>

#include <aclcur/common.h>
#include <aclcur/op.h>
#include <aclcur/reg.h>

#include <aclexpr.h>
#include <aclty.h>
#include <aclty/default.h>
#include <aclty/vec.h>

#include <aclutil/builtin.h>
#include <acldiag/loc.h>

#include <string.h>

/** one terminator builtin and the instruction it emits. matched by PREFIX,
 * like every lowered name: a suffix names the user's shape. */
struct s_ray_term {
	const char*	m_name;
	enum SpvOp_	m_op;
};

static const struct s_ray_term S_TERM[] = {
	{ "aclspv_ignore_intersection",	SpvOpIgnoreIntersectionKHR },
	{ "aclspv_terminate_ray",	SpvOpTerminateRayKHR }
};

#define	S_TERM_NUM	((aclspv_wrd_t)(sizeof(S_TERM) / sizeof(S_TERM[0])))

static const struct s_ray_term* s_term_find(const char* c_name) {
	aclspv_wrd_t i;

	ae2f_ifezerr(c_name) return 0;

	for(i = 0; i < S_TERM_NUM; ++i)
		if(aclutil_is_builtin_prefixed(c_name, S_TERM[i].m_name))
			return &S_TERM[i];

	return 0;
}

aclspv_bool_t aclemit_ray_is_term(CXCursor c_cur) {
	CXString	SPL;
	aclspv_bool_t	RET;

	unless((aclspv_cxcurkind_t)clang_getCursorKind(c_cur) == CXCursor_CallExpr)
		return 0;

	SPL = clang_getCursorSpelling(c_cur);
	RET = (aclspv_bool_t)(s_term_find((const char*)SPL.data) != 0);
	clang_disposeString(SPL);

	return RET;
}

aclspv_bool_t aclemit_ray_term(CXCursor c_cur, h_aclspv_ctx_t h_ctx) {
	const struct s_ray_term*	p_term;
	CXString			SPL;
	int				narg;

	ae2f_ifezerr(h_ctx) return 1;

	unless((aclspv_cxcurkind_t)clang_getCursorKind(c_cur) == CXCursor_CallExpr) {
		err_puts("[aclemit::ray] not a ray terminator call");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	SPL = clang_getCursorSpelling(c_cur);
	p_term = s_term_find((const char*)SPL.data);
	clang_disposeString(SPL);

	unless(p_term) {
		err_puts("[aclemit::ray] not a ray terminator call");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	/** the instruction is declared for the AnyHitKHR stage only: a call in
	 * an entry point that names another model would emit a module the
	 * validator refuses. a plain helper carries no model (MAX) — the
	 * validator's call-graph check decides a helper's stage, not this. */
	if(h_ctx->m_exec_model != (aclspv_wrd_t)SpvExecutionModelMax
			&& h_ctx->m_exec_model != (aclspv_wrd_t)SpvExecutionModelAnyHitKHR) {
		acldiag_reject_cursor_point(h_ctx, c_cur
				, ACLSPV_DIAG_CODE_RAY_TERMINATE_STAGE_INVAL
				, "the ray terminator is for the AnyHitKHR stage only"
				, (aclspv_wrd_t)(sizeof(
					"the ray terminator is for the AnyHitKHR stage only") - 1u));
		return 1;
	}

	/** the instruction's capability and extension: the any-hit entry point
	 * already declared them, a call site states them itself on first use. */
	ae2f_ifezerr(aclctx_add_extension_by_flag_cursor(
				h_ctx, "SPV_KHR_ray_tracing", c_cur))
		return 1;

	ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
				h_ctx, SpvCapabilityRayTracingKHR, c_cur))
		return 1;

	narg = clang_Cursor_getNumArguments(c_cur);

	unless(narg == 0) {
		err_prefix();
		err_call((void), fprintf(stderr
					, "[aclemit::ray] %s takes no argument\n"
					, p_term->m_name));
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	/** a result-less instruction with no operands: [op|1]. never deduplicated:
	 * the instruction is an effect. */
	ae2f_ifezerr(aclcur_cfg_opx_none(p_term->m_op, h_ctx))
		return 1;

	return 0;
}

/** one operand evaluated AT `c_ty`, which the evaluator converts to: a shader
 * may write a literal (`1`), a signed value, or a double for an f32. */
static aclspv_bool_t s_eval(
		const CXCursor			c_arg,
		aclty_id_t			c_ty,
		aclspv_id_t* ae2f_restrict	r_id,
		h_aclspv_ctx_t			h_ctx
		) {
	acltrl_t	lit;
	aclspv_id_t	id = 0;

	ae2f_ifnezerr_strict(clang_Cursor_isNull(c_arg)) {
		err_puts("[aclemit::ray] an argument is missing");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	switch(aclexpr_eval(&id, c_ty, c_arg, &lit, h_ctx)) {
		default:
		case ACLEXPR_RET_FAILURE:
		case ACLEXPR_RET_NOT_THE_CASE:
			err_puts("[aclemit::ray] an operand did not evaluate to the required type");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
			return 1;

		case ACLEXPR_RET_SUCCESS:
		case ACLEXPR_RET_SUCCESS_CONSTANT:
		case ACLEXPR_RET_SUCCESS_LITERAL:
			break;
	}

	ae2f_ifnezerr_strict(!id) {
		err_puts("[aclemit::ray] an operand has no value");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	*r_id = id;
	return 0;
}

/** the acceleration-structure operand: an object of type
 * `OpTypeAccelerationStructureKHR`. */
static aclspv_bool_t s_accel(
		const CXCursor			c_arg,
		aclspv_id_t* ae2f_restrict	r_id,
		h_aclspv_ctx_t			h_ctx
		) {
	aclspv_id_t		id = 0;
	aclty_id_t		ty = 0;
	aclty_t* ae2f_restrict	p_ty;

	ae2f_ifnezerr_strict(clang_Cursor_isNull(c_arg)) {
		err_puts("[aclemit::ray] the acceleration structure argument is missing");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	switch(aclspv_get_expr2(&id, &ty, c_arg, 0, h_ctx)) {
		default:
		case ACLEXPR_RET_FAILURE:
		case ACLEXPR_RET_NOT_THE_CASE:
			err_puts("[aclemit::ray] the acceleration structure operand did not evaluate");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
			return 1;

		case ACLEXPR_RET_SUCCESS:
		case ACLEXPR_RET_SUCCESS_CONSTANT:
		case ACLEXPR_RET_SUCCESS_LITERAL:
			break;
	}

	ae2f_ifezerr_strict((p_ty = aclty_find(ty, h_ctx)) != 0) {
		err_puts("[aclemit::ray] the acceleration structure operand has no type");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	unless(p_ty->m_class == ACLTY_ACCEL) {
		err_puts("[aclemit::ray] the operand is not an acceleration structure");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	ae2f_ifnezerr_strict(!id) {
		err_puts("[aclemit::ray] the acceleration structure operand has no value");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	*r_id = id;
	return 0;
}

/** the payload operand: an OpVariable in one of the given storage classes.
 *
 * the instruction takes the OpVariable ITSELF, not a copy of it, so the
 * pointer value is followed back to the variable that owns it
 * (`aclcur_value_var`) and its storage class is checked. */
static aclspv_bool_t s_payload_var(
		const CXCursor			c_arg,
		aclspv_wrd_t			c_sc0,
		aclspv_wrd_t			c_sc1,
		aclspv_id_t* ae2f_restrict	r_id,
		h_aclspv_ctx_t			h_ctx
		) {
	aclspv_id_t		id = 0;
	aclty_id_t		ty = 0;
	aclty_t* ae2f_restrict	p_ty;
	aclspv_id_t		var;
	aclspv_wrd_t		sc;

	ae2f_ifnezerr_strict(clang_Cursor_isNull(c_arg)) {
		err_puts("[aclemit::ray] the payload argument is missing");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	switch(aclspv_get_expr2(&id, &ty, c_arg, 0, h_ctx)) {
		default:
		case ACLEXPR_RET_FAILURE:
		case ACLEXPR_RET_NOT_THE_CASE:
			err_puts("[aclemit::ray] the payload operand did not evaluate");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
			return 1;

		case ACLEXPR_RET_SUCCESS:
		case ACLEXPR_RET_SUCCESS_CONSTANT:
		case ACLEXPR_RET_SUCCESS_LITERAL:
			break;
	}

	ae2f_ifezerr_strict((p_ty = aclty_find(ty, h_ctx)) != 0) {
		err_puts("[aclemit::ray] the payload operand has no type");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	unless(p_ty->m_class == ACLTY_PTR) {
		err_puts("[aclemit::ray] the payload operand is not a pointer");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	sc = (aclspv_wrd_t)p_ty->m_info.m_ptr.m_storage;

	unless(sc == c_sc0 || sc == c_sc1) {
		err_puts("[aclemit::ray] the payload operand has the wrong storage class");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	ae2f_ifezerr_strict(var = aclcur_value_var(id, h_ctx)) {
		err_puts("[aclemit::ray] the payload operand is not a variable");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	/** `aclcur_value_var` names the register; the instruction takes the
	 * OpVariable the register's object owns — its ADDRESS. */
	var = aclcur_reg_box_addr(var, h_ctx);

	ae2f_ifezerr_strict(var) {
		err_puts("[aclemit::ray] the payload operand owns no OpVariable");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	*r_id = var;
	return 0;
}

/** is `c_model` one of the listed entry point models? a plain helper (Max)
 * always passes: the validator's call-graph check decides its stage. */
static aclspv_bool_t s_stage_ok(
		aclspv_wrd_t			c_model,
		const aclspv_wrd_t*		rd_ok,
		aclspv_wrd_t			c_num) {
	aclspv_wrd_t i;

	if(c_model == (aclspv_wrd_t)SpvExecutionModelMax)
		return 1;

	for(i = 0; i < c_num; ++i)
		if(c_model == rd_ok[i])
			return 1;

	return 0;
}

aclspv_bool_t aclemit_ray_is_trace(CXCursor c_cur) {
	CXString	SPL;
	aclspv_bool_t	RET;

	unless((aclspv_cxcurkind_t)clang_getCursorKind(c_cur) == CXCursor_CallExpr)
		return 0;

	SPL = clang_getCursorSpelling(c_cur);
	RET = (aclspv_bool_t)(aclutil_is_builtin_prefixed(
				(const char*)SPL.data, "aclspv_trace_ray")
			|| aclutil_is_builtin_prefixed(
				(const char*)SPL.data, "aclspv_execute_callable"));
	clang_disposeString(SPL);

	return RET;
}

/** `aclspv_trace_ray(accel, flags, cull_mask, sbt_offset, sbt_stride,
 * miss_index, origin, tmin, dir, tmax, payload)` -> `OpTraceRayKHR`.
 *
 * valid in the RayGenerationKHR / ClosestHitKHR / MissKHR stages; a call in
 * another entry point is refused (`RAY_TRACE_STAGE_INVAL`). */
static aclspv_bool_t s_trace_ray(CXCursor c_cur, h_aclspv_ctx_t h_ctx) {
	aclty_id_t	ty_u32;
	aclty_id_t	ty_f32;
	aclty_id_t	ty_v3f;
	aclspv_id_t	os[11];
	unsigned char	is_val[11];
	aclspv_wrd_t	i;

	{
		static const aclspv_wrd_t OK[3] = {
			SpvExecutionModelRayGenerationKHR,
			SpvExecutionModelClosestHitKHR,
			SpvExecutionModelMissKHR
		};

		unless(s_stage_ok(h_ctx->m_exec_model, OK, 3)) {
		acldiag_reject_cursor_point(h_ctx, c_cur
				, ACLSPV_DIAG_CODE_RAY_TRACE_STAGE_INVAL
				, "aclspv_trace_ray is for the RayGenerationKHR, ClosestHitKHR and MissKHR stages only"
				, (aclspv_wrd_t)(sizeof(
					"aclspv_trace_ray is for the RayGenerationKHR, ClosestHitKHR and MissKHR stages only") - 1u));
			return 1;
		}
	}

	unless(clang_Cursor_getNumArguments(c_cur) == 11) {
		err_puts("[aclemit::ray] aclspv_trace_ray takes 11 arguments");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	ae2f_ifezerr_strict(ty_u32 = aclty_mk_default(ACLSPV_ID_U32, h_ctx)) {
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	ae2f_ifezerr_strict(ty_f32 = aclty_mk_default(ACLSPV_ID_F32, h_ctx)) {
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	ae2f_ifezerr_strict(ty_v3f = aclty_mk_vec(ACLSPV_ID_F32, 3, h_ctx)) {
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	if(s_accel(clang_Cursor_getArgument(c_cur, 0), &os[0], h_ctx))
		return 1;

	/** Ray Flags, Cull Mask, SBT Offset, SBT Stride, Miss Index: u32. */
	for(i = 1; i <= 5; ++i)
		if(s_eval(clang_Cursor_getArgument(c_cur, (unsigned)i), ty_u32, &os[i], h_ctx))
			return 1;

	/** Ray Origin (vec3), Ray Tmin (f32), Ray Direction (vec3), Ray Tmax (f32). */
	if(s_eval(clang_Cursor_getArgument(c_cur, 6), ty_v3f, &os[6], h_ctx)
			|| s_eval(clang_Cursor_getArgument(c_cur, 7), ty_f32, &os[7], h_ctx)
			|| s_eval(clang_Cursor_getArgument(c_cur, 8), ty_v3f, &os[8], h_ctx)
			|| s_eval(clang_Cursor_getArgument(c_cur, 9), ty_f32, &os[9], h_ctx))
		return 1;

	if(s_payload_var(clang_Cursor_getArgument(c_cur, 10)
				, (aclspv_wrd_t)SpvStorageClassRayPayloadKHR
				, (aclspv_wrd_t)SpvStorageClassIncomingRayPayloadKHR
				, &os[10], h_ctx))
		return 1;

	for(i = 0; i < (aclspv_wrd_t)11; ++i)
		is_val[i] = (unsigned char)(i != (aclspv_wrd_t)10);

	ae2f_ifezerr(aclcur_cfg_opx_none_n(SpvOpTraceRayKHR, os, 11, is_val, h_ctx))
		return 1;

	return 0;
}

/** `aclspv_execute_callable(sbt_index, callable_data)` -> `OpExecuteCallableKHR`.
 *
 * valid in the RayGenerationKHR / ClosestHitKHR / MissKHR / CallableKHR
 * stages; a call in another entry point is refused
 * (`RAY_CALLABLE_STAGE_INVAL`). */
static aclspv_bool_t s_execute_callable(CXCursor c_cur, h_aclspv_ctx_t h_ctx) {
	aclty_id_t	ty_u32;
	aclspv_id_t	os[2];
	unsigned char	is_val[2] = { 1, 0 };

	{
		static const aclspv_wrd_t OK[4] = {
			SpvExecutionModelRayGenerationKHR,
			SpvExecutionModelClosestHitKHR,
			SpvExecutionModelMissKHR,
			SpvExecutionModelCallableKHR
		};

		unless(s_stage_ok(h_ctx->m_exec_model, OK, 4)) {
		acldiag_reject_cursor_point(h_ctx, c_cur
				, ACLSPV_DIAG_CODE_RAY_CALLABLE_STAGE_INVAL
				, "aclspv_execute_callable is for the RayGenerationKHR, ClosestHitKHR, MissKHR and CallableKHR stages only"
				, (aclspv_wrd_t)(sizeof(
					"aclspv_execute_callable is for the RayGenerationKHR, ClosestHitKHR, MissKHR and CallableKHR stages only") - 1u));
			return 1;
		}
	}

	unless(clang_Cursor_getNumArguments(c_cur) == 2) {
		err_puts("[aclemit::ray] aclspv_execute_callable takes 2 arguments");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	ae2f_ifezerr_strict(ty_u32 = aclty_mk_default(ACLSPV_ID_U32, h_ctx)) {
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	if(s_eval(clang_Cursor_getArgument(c_cur, 0), ty_u32, &os[0], h_ctx))
		return 1;

	if(s_payload_var(clang_Cursor_getArgument(c_cur, 1)
				, (aclspv_wrd_t)SpvStorageClassCallableDataKHR
				, (aclspv_wrd_t)SpvStorageClassIncomingCallableDataKHR
				, &os[1], h_ctx))
		return 1;

	ae2f_ifezerr(aclcur_cfg_opx_none_n(SpvOpExecuteCallableKHR, os, 2, is_val, h_ctx))
		return 1;

	return 0;
}

aclspv_bool_t aclemit_ray_trace(CXCursor c_cur, h_aclspv_ctx_t h_ctx) {
	CXString	SPL;
	aclspv_bool_t	is_trace = 0;
	int		R;

	ae2f_ifezerr(h_ctx) return 1;

	unless((aclspv_cxcurkind_t)clang_getCursorKind(c_cur) == CXCursor_CallExpr) {
		err_puts("[aclemit::ray] not a ray call");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	SPL = clang_getCursorSpelling(c_cur);

	if(aclutil_is_builtin_prefixed((const char*)SPL.data, "aclspv_trace_ray"))
		is_trace = 1;

	clang_disposeString(SPL);

	/** the instruction's capability and extension: the entry point already
	 * declared them, a call site states them itself on first use. */
	ae2f_ifezerr(aclctx_add_extension_by_flag_cursor(
				h_ctx, "SPV_KHR_ray_tracing", c_cur))
		return 1;

	ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
				h_ctx, SpvCapabilityRayTracingKHR, c_cur))
		return 1;

	R = is_trace ? (int)s_trace_ray(c_cur, h_ctx)
		: (int)s_execute_callable(c_cur, h_ctx);

	return (aclspv_bool_t)R;
}
