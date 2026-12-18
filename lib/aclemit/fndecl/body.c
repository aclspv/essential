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

#include "./body.h"
#include <aclctx/err.h>
#include <aclutil/emitx.h>
#include <aclemit/body.h>
#include <aclemit/dtor.h>
#include <aclemit/root.h>
#include <aclattr/main.h>
#include <aclattr/execmodel.h>
#include <aclcur/common.h>
#include <aclcur/ssa.h>
#include <aclcur/lbl/pure.h>
#include <aclcur/lbl/dom.h>
#include <aclcur/ra/ra.h>
#include <aclcur/ra/term.h>

enum CXChildVisitResult	aclemit_fndecl_bodycfg(
		CXCursor h_cur,
		CXCursor h_fn,
		h_aclspv_ctx_t	h_ctx,
		aclspv_bool_t* ae2f_restrict	wr_is_const,
		aclspv_bool_t* ae2f_restrict	wr_is_pure
		) {
	aclemit_body_t entp_body;
	struct aclattr_execmodel_t MODEL;

	entp_body.m_ctx = h_ctx;
	entp_body.m_vid = 0;

	/** the stage this function's body belongs to: its own `aclspv_execmodel`
	 * when it is an entry point, `SpvExecutionModelMax` for a plain helper.
	 * the body emitter's stage rules (the mesh emit) read it. */
	MODEL.m_ctx = h_ctx;
	MODEL.m_model = SpvExecutionModelMax;
	clang_visitChildren(h_fn, s_attr_execmodel, &MODEL);
	h_ctx->m_exec_model = (aclspv_wrd_t)MODEL.m_model;

	h_ctx->m_count.m_fnimpl = 0;
	h_ctx->m_work_nxt = aclemit_body;
	h_ctx->m_work_data = &entp_body;

	/** statement expressions are carved on demand from inside expression
	 * evaluation, where the body visitor cannot be reached directly. */
	h_ctx->m_stmtexpr = aclemit_body_stmtexpr;

	clang_visitChildren(
			h_cur
			, s_aclattr_main
			, h_ctx);

	aclctx_err_check(h_ctx) {
		(void)aclemit_dtor_pop(h_ctx);
		return CXChildVisit_Break;
	}

	(void)aclemit_dtor_pop(h_ctx);
	aclemit_dtor_end(h_ctx);

	/** post-carve, pre-emit: complete the loop-header phi chains with
	 * the final-graph back-edge carries (the back edge is not part of
	 * the graph while the header's reads resolve). */
	aclctx_err_check2(h_ctx, aclcur_ssa_loop_carry_fill(h_ctx))
		return CXChildVisit_Break;

	/** the per-function pipeline: the analyses first (dominance, behind
	 * ACLSPV_CTX_FLAG0_DOM), then the register-allocation stage and its
	 * transformations (the transformations keep their own flags). the graph is final here,
	 * so every analysis describes the whole function. see aclcur/ra/pipe.h. */
	aclctx_err_check2(h_ctx, aclcur_ra_run(h_ctx))
		return CXChildVisit_Break;

	/** the cursor graph is final here: carve is done and aclcur_emit has
	 * not mutated the reference counts yet. capture the function-level
	 * purity now, because the arena is reset at FunctionEnd below, so this
	 * is the only point where the whole function is inspectable. */
	aclctx_err_check2(h_ctx, aclcur_fn_cfg_pure(h_ctx))
		return CXChildVisit_Break;

	if(wr_is_const)	*wr_is_const	= aclcur_fn_is_const(h_ctx);
	if(wr_is_pure)	*wr_is_pure	= aclcur_fn_is_pure(h_ctx);

	/** flush the cursor graph into m_fnimpl: labels, branches, ops, and
	 * register storage (OpVariable) via the register interfaces. */
	aclctx_err_check2(h_ctx, aclcur_emit(h_ctx))
		return CXChildVisit_Break;

	if(h_ctx->m_count.m_fnimpl) {
		ae2f_ifnezerr_strict(s_aclmem_cgrow2(
				&h_ctx->m_section.m_fndef
				, h_ctx->m_count.m_fndef + h_ctx->m_count.m_fnimpl
				, sizeof(aclspv_wrd_t)
				, ACLSPV_COMPILE_ALLOC_FAILED
			       )) return CXChildVisit_Break;

		memcpy(
				aclutil_get_wrd_of_vec(&h_ctx->m_section.m_fndef) + h_ctx->m_count.m_fndef
				, h_ctx->m_section.m_fnimpl.m_p
				, (size_t)aclutil_count_to_sz(h_ctx->m_count.m_fnimpl)
		      );

		h_ctx->m_count.m_fndef += h_ctx->m_count.m_fnimpl;
	}

	/** the last block the emitter writes must be terminated before
	 * OpFunctionEnd. the termination analysis is the authority (see
	 * aclcur/ra/term.h): the carve-time `fnret` flag only describes the last
	 * top-level path — a statement written after a terminator resets it —
	 * so it cannot answer this. the analysis sees the emitted blocks and
	 * their terminators, `OpEmitMeshTasksEXT` included. */
	if(aclcur_term_tail_needs_term(h_ctx)) {
		/** falling off the end of a void function is a plain return.
		 * a non-void function reaching here returned on no known path (its
		 * merge block is dead); plain OpReturn is illegal there. */
		ae2f_ifezerr(h_ctx->m_count.m_fndef = emit_opcode(
					&h_ctx->m_section.m_fndef
					, h_ctx->m_count.m_fndef
					, aclcur_get_retty(h_ctx) == ACLSPV_ID_VOID
						? SpvOpReturn
						: SpvOpUnreachable
					, 0)) {
			_aclctx_err(h_ctx, ACLSPV_COMPILE_ALLOC_FAILED);
			return CXChildVisit_Break;
		}
	}



	ae2f_ifezerr(h_ctx->m_count.m_fndef = emit_opcode(
				&h_ctx->m_section.m_fndef
				, h_ctx->m_count.m_fndef
				, SpvOpFunctionEnd, 0
				)) {
		_aclctx_err(h_ctx, ACLSPV_COMPILE_ALLOC_FAILED);
		return CXChildVisit_Break;
	}


	/** the function is complete: the bundle described a graph that is about to
	 * be reset, so it is released rather than left to go stale. */
	aclcur_dom_free(h_ctx);
	aclcur_term_free(h_ctx);

	h_ctx->m_num_cursor = 0;

	/** the body is out: a later expression evaluation is not allowed to
	 * carve statements into the finished function. */
	h_ctx->m_stmtexpr	= 0;

	h_ctx->m_work_data	= h_ctx;
	h_ctx->m_work_nxt	= aclemit_root;
	return CXChildVisit_Continue;
}
