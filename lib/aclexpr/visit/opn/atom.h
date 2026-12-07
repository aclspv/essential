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

#ifndef	aclexpr_visit_opn_atom_h
#define	aclexpr_visit_opn_atom_h

#include "../../op.h"
#include "../api.h"

#include <aclutil/scale.h>
#include <util/visitfromroot.h>
#include <aclutil/wrdemit.h>
#include <aclutil/builtin.h>

#include <aclty.h>
#include <aclmem.h>
#include <aclctx/err.h>
#include <acldiag/loc.h>
#include <util/log.h>

/** one `aclspv_atom_*` builtin's argument shape. */
struct s_atom {
	/** the builtin's spelling, matched as a PREFIX (a suffix may name the
	 * user's own declaration). */
	const char*		m_name;
	enum ACLEXPR_ATOM_	m_op;
	/** the call's argument count, including the pointer and the constant
	 * scope / semantics words. */
	aclspv_wrd_t		m_narg;
	/** how many of those arguments are VALUE operands: the pointer and the
	 * value(s). */
	aclspv_wrd_t		m_nval;
	/** how many are CONSTANT words: scope and memory semantics. */
	aclspv_wrd_t		m_nconst;
};

/** the atomic builtins.
 *
 * the constant words sit immediately after the pointer in every signature,
 * exactly where the SPIR-V instruction takes them: Pointer, Scope,
 * Memory Semantics, [Unequal Memory Semantics,] Value(s). compare-exchange
 * is the only one with two semantics words, so it is also the only one with
 * six arguments.
 * */
static const struct s_atom S_ATOM[] = {
	/** ptr, scope, sem_equal, sem_unequal, value, comparator */
	{ "aclspv_atom_compare_exchange"
		, ACLEXPR_ATOM_COMPARE_EXCHANGE, 6, 3, 3 },

	/** ptr, scope, sem */
	{ "aclspv_atom_increment", ACLEXPR_ATOM_INCREMENT, 3, 1, 2 },
	{ "aclspv_atom_decrement", ACLEXPR_ATOM_DECREMENT, 3, 1, 2 },
	{ "aclspv_atom_load",	ACLEXPR_ATOM_LOAD,	3, 1, 2 },

	/** ptr, scope, sem, value */
	{ "aclspv_atom_store",	ACLEXPR_ATOM_STORE,	4, 2, 2 },
	{ "aclspv_atom_exchange",	ACLEXPR_ATOM_EXCHANGE,	4, 2, 2 },
	{ "aclspv_atom_add",	ACLEXPR_ATOM_ADD,	4, 2, 2 },
	{ "aclspv_atom_sub",	ACLEXPR_ATOM_SUB,	4, 2, 2 },
	{ "aclspv_atom_min",	ACLEXPR_ATOM_MIN,	4, 2, 2 },
	{ "aclspv_atom_max",	ACLEXPR_ATOM_MAX,	4, 2, 2 },
	{ "aclspv_atom_and",	ACLEXPR_ATOM_AND,	4, 2, 2 },
	{ "aclspv_atom_or",	ACLEXPR_ATOM_OR,	4, 2, 2 },
	{ "aclspv_atom_xor",	ACLEXPR_ATOM_XOR,	4, 2, 2 }
};

#define	S_ATOM_NUM	((aclspv_wrd_t)(sizeof(S_ATOM) / sizeof(S_ATOM[0])))

static const struct s_atom* s_atom_find(const char* c_name) {
	aclspv_wrd_t i;

	ae2f_ifezerr(c_name) return 0;

	for(i = 0; i < S_ATOM_NUM; ++i)
		if(aclutil_is_builtin_prefixed(c_name, S_ATOM[i].m_name))
			return &S_ATOM[i];

	return 0;
}

/** fold one constant word argument.
 *
 * an atomic's scope and memory semantics are CONSTANTS, not runtime operands:
 * an argument that does not evaluate to a word-sized non-negative integer is
 * a rejection. */
static aclspv_bool_t s_atom_word(
		const CXCursor			c_arg,
		aclspv_wrd_t* ae2f_restrict	r_word,
		h_aclspv_ctx_t			h_ctx
		) {
	const CXEvalResult	EVAL = clang_Cursor_Evaluate(c_arg);
	aclspv_wrd2_t		VAL;

	if(!EVAL) {
		err_puts("[visit::opn::atom] an atomic scope/semantics is not a constant");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	if(clang_EvalResult_getKind(EVAL) != CXEval_Int) {
		err_puts("[visit::opn::atom] an atomic scope/semantics is not an integer");
		clang_EvalResult_dispose(EVAL);
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	VAL = (aclspv_wrd2_t)clang_EvalResult_getAsUnsigned(EVAL);
	clang_EvalResult_dispose(EVAL);

	if(VAL > 0xFFFFFFFFu) {
		err_puts("[visit::opn::atom] an atomic scope/semantics does not fit in a word");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	*r_word = (aclspv_wrd_t)VAL;
	return 0;
}

/* the Memory Semantics order bits (SPIR-V 3.2.24). at most one of the four
 * may be set; requesting both Acquire and Release is `AcquireRelease`, not two
 * bits. */
enum {
	S_ATOM_SEM_ACQUIRE		= 0x2,
	S_ATOM_SEM_RELEASE		= 0x4,
	S_ATOM_SEM_ACQUIRE_RELEASE	= 0x8,
	S_ATOM_SEM_SEQUENTIALLY_CONSISTENT	= 0x10
};

/** the Memory Semantics storage-class bits that follow the order bits:
 * WorkgroupMemory onward. a non-Relaxed order in a Vulkan module must name at
 * least one of them. */
#define	S_ATOM_SEM_STORAGE_CLASS	((aclspv_wrd_t)0xFFFFFF00u)

/** true when `c_op` stores without returning a value.
 *
 * `aclspv_atom_store` is the only such shape this compiler supports. it is a
 * plain store: an Acquire side would have no load to order against, and the
 * Vulkan validation rules refuse `Acquire` / `AcquireRelease` on it. */
static aclspv_bool_t s_atom_is_store(const enum ACLEXPR_ATOM_ c_op) {
	return (aclspv_bool_t)(c_op == ACLEXPR_ATOM_STORE);
}

/** the atomic memory-semantics rule.
 *
 * the two words are INTEGER CONSTANTS, so the order they ask for is known
 * here, before the instruction is emitted. refuses:
 *
 *  - `Acquire` or `AcquireRelease` on a store-only shape, whatever the lane;
 *  - a non-Relaxed order that names no storage-class bit outside the OpenCL
 *    lane.
 *
 * returns 0 when the words pass or the rule does not apply.
 * */
static aclspv_bool_t s_atom_semantics(
		const struct s_atom*	c_atom,
		const aclspv_wrd_t	c_sem,
		const CXCursor		c_cur,
		const h_aclspv_ctx_t	h_ctx
		) {
	const aclspv_wrd_t	ORDER = c_sem & (S_ATOM_SEM_ACQUIRE
			| S_ATOM_SEM_RELEASE
			| S_ATOM_SEM_ACQUIRE_RELEASE
			| S_ATOM_SEM_SEQUENTIALLY_CONSISTENT);

	if(s_atom_is_store(c_atom->m_op)
			&& (ORDER & (S_ATOM_SEM_ACQUIRE | S_ATOM_SEM_ACQUIRE_RELEASE))) {
		const char MSG[] =
			"[visit::opn::atom] an atomically stored value has no load to "
			"order against: Acquire and AcquireRelease are not valid memory "
			"semantics for a pure store. use Release, Relaxed, or "
			"SequentiallyConsistent";

		err_call((void), fprintf(stderr, "%s"
					, "[visit::opn::atom] Acquire/AcquireRelease on a store\n"));
		acldiag_reject_cursor(h_ctx, c_cur, ACLSPV_DIAG_CODE_ATOM_SEMANTICS
				, MSG, (aclspv_wrd_t)(sizeof(MSG) - 1u));
		_aclctx_err(h_ctx, ACLSPV_COMPILE_REJECT);
		return 1;
	}

	/** the OpenCL lane has no such rule; every other lane is the Vulkan
	 * shader lane (see aclemit_fndecl_entp). a shader module needs a
	 * storage-class bit on a non-Relaxed order to know which memory the
	 * access is synchronised in. */
	if(h_ctx->m_usrcfg.m_mdl_mem == (aclspv_wrd_t)SpvMemoryModelOpenCL)
		return 0;

	if(!ORDER || (c_sem & S_ATOM_SEM_STORAGE_CLASS))
		return 0;

	{
		const char MSG[] =
			"[visit::opn::atom] a non-Relaxed memory order in a Vulkan module "
			"must also name the memory it applies to (WorkgroupMemory, "
			"CrossWorkgroupMemory, AtomicCounterMemory, ImageMemory, "
			"or UniformMemory)";

		err_call((void), fprintf(stderr, "%s"
					, "[visit::opn::atom] semantics names no storage class\n"));
		acldiag_reject_cursor(h_ctx, c_cur, ACLSPV_DIAG_CODE_ATOM_SEMANTICS
				, MSG, (aclspv_wrd_t)(sizeof(MSG) - 1u));
	}
	_aclctx_err(h_ctx, ACLSPV_COMPILE_REJECT);
	return 1;
}

/** the argument index of value operand `c_i`.
 *
 * operand 0 is the pointer; the constant words follow it, then the remaining
 * value operands:
 *
 *	ptr, [scope, sem, (sem_unequal),] value[, comparator]
 * */
ae2f_inline_f static aclspv_wrd_t s_atom_argidx(
		const struct s_atom*	c_atom,
		aclspv_wrd_t		c_i
		) {
	if(!c_i)
		return 0;

	return (aclspv_wrd_t)(c_atom->m_nconst + c_i);
}

/** `aclspv_atom_*` — SPIR-V 3.3.18 atomic instructions.
 *
 * the visit collects only the VALUE operands (the pointer and the value(s));
 * the scope and memory-semantics words are read off the cursor here, exactly
 * as the barrier lane reads them, and ride in the scale's meta extras. the
 * carve then folds each word into an OpConstant of the u32 parameter type.
 *
 * the result type is the call's own type except for the result-less store.
 * the concrete SpvOp is chosen by the carve from the pointee type.
 * */
ae2f_inline_f static aclexpr_visit_lbl_t aclexpr_visit_opn_atom(
		const CXCursor				c_cur,
		struct aclexpr_visit_data* ae2f_restrict	rdwr_data,
		aclexpr_visit_lbl_t			c_lbl_success,
		aclexpr_visit_lbl_t			c_lbl_fail,
		aclexpr_visit_lbl_t			c_lbl_pass,
		aclspv_wrd_t				c_opcode
		) {
	const struct s_atom* ae2f_restrict	P;
	x_scale* ae2f_restrict			NEW_SCALE;
	aclspv_wrd_t* ae2f_restrict		VEC;
	aclspv_wrd_t				WORDS[3] = { 0, 0, 0 };
	CXString				SPL;
	aclspv_wrd_t				i;

	if(c_cur.kind != CXCursor_CallExpr)
		return c_lbl_pass;

	SPL = clang_getCursorSpelling(c_cur);
	P = s_atom_find(SPL.data);
	clang_disposeString(SPL);

	unless(P)
		return c_lbl_pass;

	ae2f_ifnezerr_strict(clang_Cursor_getNumArguments(c_cur)
			!= (int)P->m_narg) {
		err_prefix();
		err_call((void), fprintf(stderr
					, "[visit::opn::atom] %s takes %u argument(s)\n"
					, P->m_name
					, (unsigned)P->m_narg));
		_aclctx_err(rdwr_data->m_ctx, ACLSPV_COMPILE_UNHANDLED);
		return c_lbl_fail;
	}

	/** every constant is read BEFORE the scale exists: the scale's buffer
	 * may move when a nested visit grows the vector. */
	for(i = 0; i < P->m_nconst; ++i) {
		const CXCursor ARG = clang_Cursor_getArgument(
				c_cur, (unsigned)(1 + i));

		ae2f_ifnezerr_strict(clang_Cursor_isNull(ARG)) {
			err_puts("[visit::opn::atom] an atomic argument is missing");
			_aclctx_err(rdwr_data->m_ctx, ACLSPV_COMPILE_UNHANDLED);
			return c_lbl_fail;
		}

		if(s_atom_word(ARG, &WORDS[i], rdwr_data->m_ctx))
			return c_lbl_fail;
	}

	/** the semantics word is a constant, so the order it asks for is known
	 * before anything is emitted: refuse one this instruction cannot carry.
	 * WORDS[1] is the (equal) semantics word in every shape. */
	if(P->m_nconst > 1u
			&& s_atom_semantics(P, WORDS[1], c_cur, rdwr_data->m_ctx))
		return c_lbl_fail;

	NEW_SCALE = mk_scale_from_vec(
			&rdwr_data->m_ctx->m_body.m_bootscale
			, (aclspv_wrd_t)(aclutil_count_to_sz(
					ACLEXPR_OPBINCFG_END + P->m_nval)
				+ (sizeof(aclexpr_opbincfg_extra)
					* ((size_t)P->m_nval + (size_t)P->m_nconst)))
			);
	ae2f_ifezerr(NEW_SCALE)
		return c_lbl_fail;

	VEC = get_buf_from_scale2(
			aclspv_wrd_t
			, &rdwr_data->m_ctx->m_body.m_bootscale
			, *NEW_SCALE);

	ae2f_ifezerr(VEC)
		return c_lbl_fail;

	VEC[ACLEXPR_OPBINCFG_NUMOPRND]		= P->m_nval;
	VEC[ACLEXPR_OPBINCFG_SPECCONSTANTOP]	= (aclspv_wrd_t)P->m_op;
	VEC[ACLEXPR_OPBINCFG_RESID]		= 0;
	VEC[ACLEXPR_OPBINCFG_OPCODE]		= c_opcode;

	aclmemzero(
			&VEC[ACLEXPR_OPBINCFG_END + P->m_nval]
			, (aclspv_wrd_t)(sizeof(aclexpr_opbincfg_extra)
				* ((size_t)P->m_nval + (size_t)P->m_nconst)));

	/** the constants sit after the value operands' own extras. */
	for(i = 0; i < P->m_nconst; ++i)
		((aclexpr_opbincfg_extra* ae2f_restrict)(void*)
		 &VEC[ACLEXPR_OPBINCFG_END + P->m_nval])
			[P->m_nval + i].m_literal.m_wrd = WORDS[i];

	/** a store is result-less; every other atomic produces the old value, of
	 * the call's own type (the pointee, checked by the carve). */
	if(P->m_op != ACLEXPR_ATOM_STORE) {
		ae2f_ifezerr(VEC[ACLEXPR_OPBINCFG_RESTYID]
				= aclty_mk_by_cursor_default2(
					c_cur, rdwr_data->m_ctx)) {
			err_prefix();
			err_call((void), fprintf(stderr
						, "[visit::opn::atom] cannot type the result of %s\n"
						, P->m_name));
			_aclctx_err(rdwr_data->m_ctx, ACLSPV_COMPILE_UNHANDLED);
			return c_lbl_fail;
		}
	}

	/** the matching command counter, as OP_RECURSE would push for a normal
	 * operator. */
	ae2f_ifnezerr_strict(s_aclmem_cgrow2(
				&rdwr_data->m_ctx->m_body.m_cmdcountstck
				, rdwr_data->m_num_cmdcounter + 1
				, sizeof(aclexpr_cmdcounterstckelm)
				, ACLSPV_COMPILE_ALLOC_FAILED))
		return c_lbl_fail;

	(void)++rdwr_data->m_num_cmdcounter;
	((aclexpr_cmdcounterstckelm* ae2f_restrict)
	 rdwr_data->m_ctx->m_body.m_cmdcountstck.m_p)
		[rdwr_data->m_num_cmdcounter - 1].m_count_oprnd = 0;

	for(i = 0; i < P->m_nval; ++i) {
		const CXCursor ARG = clang_Cursor_getArgument(
				c_cur, (unsigned)s_atom_argidx(P, i));

		ae2f_ifnezerr_strict(clang_Cursor_isNull(ARG)) {
			err_puts("[visit::opn::atom] an atomic value operand is missing");
			_aclctx_err(rdwr_data->m_ctx, ACLSPV_COMPILE_UNHANDLED);
			return c_lbl_fail;
		}

		(void)aclutil_visitfromroot(ARG, aclexpr_visit, rdwr_data);

		aclctx_err_check(rdwr_data->m_ctx)
			return c_lbl_fail;
	}

	return c_lbl_success;
}

#endif
