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

#include "./sync.h"

#include <aclctx/err.h>

#include <aclcur/common.h>
#include <aclcur/op.h>

#include <aclexpr.h>
#include <aclty.h>

#include <aclctx/capability.h>
#include <aclctx/extension.h>

#include <aclcfg/ocl.h>

#include <string.h>
#include <aclutil/builtin.h>

/** one barrier's shape. */
struct s_sync {
	/** the builtin's spelling: a PREFIX, so a suffix may name the shape. */
	const char*	m_name;
	enum SpvOp_	m_op;
	/** the instruction's word count, which is also the builtin's argument
	 * count. */
	aclspv_wrd_t	m_narg;
	/** 1 when operand 0 is a VALUE (the named barrier object), not a
	 * scope/semantics constant. */
	aclspv_bool_t	m_first_value;
};

/** the synchronisation builtins and the instruction each one emits. */
static const struct s_sync S_SYNC[] = {
	/** the SPLIT spellings come FIRST: `s_find` matches by prefix, and
	 * `aclspv_ctlbar_arrive` starts with `aclspv_ctlbar`. */
	/** scope_exec, scope_mem, mem_sem */
	{ "aclspv_ctlbar_arrive",	SpvOpControlBarrierArriveEXT,	3, 0 },
	{ "aclspv_ctlbar_wait",	SpvOpControlBarrierWaitEXT,	3, 0 },

	/** scope_exec, scope_mem, mem_sem */
	{ "aclspv_ctlbar",	SpvOpControlBarrier,	3, 0 },
	/** scope_mem, mem_sem */
	{ "aclspv_membar",	SpvOpMemoryBarrier,	2, 0 },
	/** nbar value, scope_mem, mem_sem */
	{ "aclspv_nmembar",	SpvOpMemoryNamedBarrier,	3, 1 }
};

#define	S_NUM_SYNC	((aclspv_wrd_t)(sizeof(S_SYNC) / sizeof(S_SYNC[0])))

static const struct s_sync* s_find(const char* c_name) {
	aclspv_wrd_t i;

	ae2f_ifezerr(c_name) return 0;

	/** matched by PREFIX, like every lowered name: a suffix names the user's
	 * shape, so one lowering serves the spellings that carry its name. */
	for(i = 0; i < S_NUM_SYNC; ++i)
		if(aclutil_is_builtin_prefixed(c_name, S_SYNC[i].m_name))
			return &S_SYNC[i];

	return 0;
}

/** the constant word a barrier argument folds to.
 *
 * a barrier takes scopes and semantics masks, never a value: an argument that
 * does not evaluate to a non-negative integer that fits a word is a
 * rejection, not a runtime operand. */
static aclspv_bool_t s_arg_word(
		const CXCursor			c_arg,
		aclspv_wrd_t* ae2f_restrict	r_word,
		h_aclspv_ctx_t			h_ctx
		) {
	const CXEvalResult	EVAL = clang_Cursor_Evaluate(c_arg);
	aclspv_wrd2_t		VAL;

	if(!EVAL) {
		err_puts("[aclemit::sync] a barrier argument is not a constant");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
		return 1;
	}

	if(clang_EvalResult_getKind(EVAL) != CXEval_Int) {
		err_puts("[aclemit::sync] a barrier argument is not an integer");
		clang_EvalResult_dispose(EVAL);
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
		return 1;
	}

	VAL = (aclspv_wrd2_t)clang_EvalResult_getAsUnsigned(EVAL);
	clang_EvalResult_dispose(EVAL);

	/** a scope / semantics word is one word wide. */
	if(VAL > 0xFFFFFFFFu) {
		err_puts("[aclemit::sync] a barrier argument does not fit in a word");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
		return 1;
	}

	*r_word = (aclspv_wrd_t)VAL;
	return 0;
}

aclspv_bool_t aclemit_sync_is_barrier(CXCursor c_cur) {
	CXString			SPL;
	aclspv_bool_t			RET;

	unless((aclspv_cxcurkind_t)clang_getCursorKind(c_cur) == CXCursor_CallExpr)
		return 0;

	SPL = clang_getCursorSpelling(c_cur);
	RET = (aclspv_bool_t)(s_find((const char*)SPL.data) != 0);
	clang_disposeString(SPL);

	return RET;
}

/** the OpenCL memory-order bits; storage-class bits may ride along. */
#define	S_SYNC_ORDER_MASK	((aclspv_wrd_t)(	\
			SpvMemorySemanticsAcquireMask		\
			| SpvMemorySemanticsReleaseMask		\
			| SpvMemorySemanticsAcquireReleaseMask	\
			| SpvMemorySemanticsSequentiallyConsistentMask))

static aclspv_bool_t s_sync_order_ok(const aclspv_wrd_t c_sem) {
	switch((unsigned)(c_sem & S_SYNC_ORDER_MASK)) {
		case (unsigned)SpvMemorySemanticsMaskNone:
		case (unsigned)SpvMemorySemanticsAcquireMask:
		case (unsigned)SpvMemorySemanticsReleaseMask:
		case (unsigned)SpvMemorySemanticsAcquireReleaseMask:
		case (unsigned)SpvMemorySemanticsSequentiallyConsistentMask:
			return 1;

		default:
			return 0;
	}
}

/** OpenCL's barrier set is the work-group barrier and the memory barrier.
 *
 * 1.2 requires Workgroup memory scope and SequentiallyConsistent order.  from
 * 2.0 the memory scope may be CrossDevice, Device, Workgroup or Invocation;
 * Subgroup starts at 2.1.  the execution scope stays Workgroup: these are the
 * work-group barrier spellings. */
static aclspv_bool_t s_sync_cl(
		const struct s_sync*		c_sync,
		const aclspv_wrd_t*		c_words,
		h_aclspv_ctx_t			h_ctx
		) {
	const aclspv_bool_t c_2 = aclcfg_ocl_at_least(h_ctx, 2, 0);
	const aclspv_wrd_t SCOPE = c_sync->m_op == SpvOpMemoryBarrier
		? c_words[0] : c_words[1];
	const aclspv_wrd_t SEM = c_sync->m_op == SpvOpMemoryBarrier
		? c_words[1] : c_words[2];

	switch((unsigned)c_sync->m_op) {
		case (unsigned)SpvOpControlBarrier:
			if(c_words[0] != (aclspv_wrd_t)SpvScopeWorkgroup) {
				err_puts("[aclemit::sync] an OpenCL work-group barrier needs Workgroup execution scope");
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
				return 1;
			}

			break;

		case (unsigned)SpvOpMemoryBarrier:
			break;

		case (unsigned)SpvOpControlBarrierArriveEXT:
		case (unsigned)SpvOpControlBarrierWaitEXT:
		case (unsigned)SpvOpMemoryNamedBarrier:
		default:
			err_puts("[aclemit::sync] this barrier is not available in the OpenCL lane");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
			return 1;
	}

	if(!c_2) {
		if(SCOPE != (aclspv_wrd_t)SpvScopeWorkgroup) {
			err_puts("[aclemit::sync] OpenCL 1.2 needs Workgroup memory scope");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
			return 1;
		}

		if((SEM & S_SYNC_ORDER_MASK)
				!= (aclspv_wrd_t)SpvMemorySemanticsSequentiallyConsistentMask) {
			err_puts("[aclemit::sync] OpenCL 1.2 needs SequentiallyConsistent order");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
			return 1;
		}

		return 0;
	}

	if(SCOPE > (aclspv_wrd_t)SpvScopeInvocation
			|| (SCOPE == (aclspv_wrd_t)SpvScopeSubgroup
				&& !aclcfg_ocl_at_least(h_ctx, 2, 1))) {
		err_puts("[aclemit::sync] invalid OpenCL memory scope");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
		return 1;
	}

	if(!s_sync_order_ok(SEM)) {
		err_puts("[aclemit::sync] invalid OpenCL memory order");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
		return 1;
	}

	return 0;
}

aclspv_bool_t aclemit_sync_barrier(CXCursor c_cur, h_aclspv_ctx_t h_ctx) {
	const struct s_sync*	p_sync;
	CXString		SPL;
	/* every element is written before use: the count is the instruction's
	 * word count, which is at most 3. */
	aclspv_wrd_t		WORDS[4] = { 0, 0, 0, 0 };
	aclspv_id_t		BAR = 0;
	aclspv_wrd_t		I_FROM = 0;
	aclspv_wrd_t		i;

	ae2f_ifezerr(h_ctx) return 1;

	unless((aclspv_cxcurkind_t)clang_getCursorKind(c_cur) == CXCursor_CallExpr) {
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
		return 1;
	}

	SPL = clang_getCursorSpelling(c_cur);
	p_sync = s_find((const char*)SPL.data);
	clang_disposeString(SPL);

	unless(p_sync) {
		err_puts("[aclemit::sync] not a barrier call");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
		return 1;
	}

	/** a split barrier is `OpControlBarrier` broken in two, and it lives in
	 * an EXTENSION: `SplitBarrierEXT` and `SPV_EXT_split_barrier` are added on
	 * first use, unless the caller owns capabilities and extensions itself
	 * (`ACLSPV_CTX_FLAG0_EXPLICIT_CAPABILITY` / `_EXTENSION`). */
	if(p_sync->m_op == SpvOpControlBarrierArriveEXT
			|| p_sync->m_op == SpvOpControlBarrierWaitEXT) {
		ae2f_ifezerr(aclctx_add_capability_by_flag(
					h_ctx, SpvCapabilitySplitBarrierEXT))
			return 1;

		ae2f_ifezerr(aclctx_add_extension_by_flag(
					h_ctx, "SPV_EXT_split_barrier"))
			return 1;
	}

	ae2f_ifnezerr_strict(clang_Cursor_getNumArguments(c_cur)
			!= (int)p_sync->m_narg) {
		err_prefix();
		err_call((void), fprintf(stderr
					, "[aclemit::sync] %s takes %u argument(s)\n"
					, p_sync->m_name
					, (unsigned)p_sync->m_narg));

		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
		return 1;
	}

	/** a named barrier's first operand is a VALUE: it is evaluated as an
	 * expression, so the object `aclspv_nbar_init` made (however it was
	 * spelled — a local, a nested call) reaches the wait. */
	if(p_sync->m_first_value) {
		const CXCursor ARG = clang_Cursor_getArgument(c_cur, 0);
		aclty_id_t	ty = 0;
		aclspv_id_t	id = 0;

		ae2f_ifnezerr_strict(clang_Cursor_isNull(ARG)) {
			err_puts("[aclemit::sync] a barrier argument is missing");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
			return 1;
		}

		switch(aclspv_get_expr2(&id, &ty, ARG, 0, h_ctx)) {
			default:
			case ACLEXPR_RET_NOT_THE_CASE:
			case ACLEXPR_RET_FAILURE:
				err_puts("[aclemit::sync] the named barrier operand did not evaluate");
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
				return 1;

			case ACLEXPR_RET_SUCCESS:
			case ACLEXPR_RET_SUCCESS_CONSTANT:
			case ACLEXPR_RET_SUCCESS_LITERAL:
				break;
		}

		{
			const aclty_t* const ae2f_restrict P = aclty_find(ty, h_ctx);

			unless(P && P->m_class == ACLTY_NBAR) {
				err_puts("[aclemit::sync] the operand is not a named barrier");
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
				return 1;
			}
		}

		ae2f_ifnezerr_strict(!id) {
			err_puts("[aclemit::sync] the named barrier has no value");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
			return 1;
		}

		BAR = id;
		I_FROM = 1;
	}

	/** every remaining argument is checked BEFORE the instruction's node
	 * exists: a node is appended to the arena, and a later instruction of the
	 * block (the next statement's) must not land in front of it. */
	for(i = I_FROM; i < p_sync->m_narg; ++i) {
		const CXCursor ARG = clang_Cursor_getArgument(c_cur, (unsigned)i);

		ae2f_ifnezerr_strict(clang_Cursor_isNull(ARG)) {
			err_puts("[aclemit::sync] a barrier argument is missing");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_BODY);
			return 1;
		}

		if(s_arg_word(ARG, &WORDS[i], h_ctx))
			return 1;
	}

	if(h_ctx->m_usrcfg.m_mdl_mem == (aclspv_wrd_t)SpvMemoryModelOpenCL
			&& s_sync_cl(p_sync, WORDS, h_ctx))
		return 1;

	if(p_sync->m_first_value) {
		ae2f_ifezerr(aclcur_cfg_nmembar(
					BAR, WORDS[1], WORDS[2], h_ctx))
			return 1;
	}
	else {
		ae2f_ifezerr(aclcur_cfg_barrier(
					p_sync->m_op, WORDS, p_sync->m_narg, h_ctx))
			return 1;
	}

	return 0;
}
