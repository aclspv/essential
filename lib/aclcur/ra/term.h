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

/** @file aclcur/ra/term.h
 *
 * the termination / reachability analysis of the current function: which
 * blocks end in a terminator, which blocks can be reached from the root, and
 * which blocks hold code after a terminator statement.
 *
 * the analysis is ALWAYS run (a row with no flag in the RA pipeline), because
 * the function emitter asks it whether the last emitted block still needs a
 * fall-off terminator — that is no longer the carve-time `fnret` flag's job.
 * with `ACLSPV_CTX_FLAG0_ERROR_CODE_AFTER_TERM` set, a block holding code after
 * a terminator is reported as a reject (`ACLSPV_DIAG_CODE_CODE_AFTER_TERM`)
 * instead of being silently ignored as dead code.
 * */

#ifndef	aclcur_ra_term_h
#define	aclcur_ra_term_h

#include <aclspv.h>
#include "../../acldef.h"
#include "../lbl/id.h"
#include "../../aclcur.h"

/** per-block flags of the termination analysis (the entry in m_term.m_blk). */
enum aclcur_term_blk_ {
	/** the block ends in a terminator (its tail is `aclcur_term_of` != NONE). */
	ACLCUR_TERM_BLK_TERMINATED	= 1u << 0,

	/** the block is reachable from the root through the block edges: a J
	 * target, any JC target (true / false / merge / continue), a SW target
	 * (default / merge / a case), or the root itself. */
	ACLCUR_TERM_BLK_REACHABLE	= 1u << 1,

	/** the block holds CODE AFTER A TERMINATOR: it is unreachable from the
	 * root, not empty (it has at least one instruction), and the block
	 * physically before it ends in a terminator. that is the shape the body
	 * emitter leaves for statements written after `return`, `break`, `goto`
	 * or `aclspv_emit_mesh_tasks`. */
	ACLCUR_TERM_BLK_AFTER_TERM	= 1u << 2
};

/** run the termination analysis over the current cursor buffer (a row with no
 * flag in the RA analyses table, so it runs for every function).
 *
 * @return ACLSPV_COMPILE_OK or the context's allocation failure. */
aclspv_compile_t	aclcur_term_pass(h_aclspv_ctx_t h_ctx);

/** describe the current cursor buffer if it is not described yet. */
aclspv_compile_t	aclcur_term_build(h_aclspv_ctx_t h_ctx);

/** release what the analysis holds (called when the cursor buffer is reset
 * for the next function). */
void	aclcur_term_free(h_aclspv_ctx_t h_ctx);

/** false when the analysis is stale: the cursor buffer changed under it. */
aclspv_bool_t	aclcur_term_ready(const x_aclspv_ctx* ae2f_restrict h_ctx);

/** the flags of the block carrying label id `c_lbl`, or 0 when absent. */
aclspv_wrd_t	aclcur_term_blk(const x_aclspv_ctx* ae2f_restrict h_ctx, aclcur_lblid_t c_lbl);

/** does the last block the emitter writes still need a fall-off terminator
 * (OpReturn / OpUnreachable)?
 *
 * the answer is a property of the graph, not of the carve order: the last
 * EMITTED block is the one with the greatest cursor index among the blocks
 * the emitter writes (the root and every reachable block — the same set the
 * power-off sweep in aclcur/emit.c keeps). a block whose tail is a terminator
 * needs nothing appended. */
aclspv_bool_t	aclcur_term_tail_needs_term(h_aclspv_ctx_t h_ctx);

/** how many blocks hold code after a terminator statement. */
aclspv_wrd_t	aclcur_term_num_after_term(h_aclspv_ctx_t h_ctx);

/** the cursor index of the block holding code after a terminator, or
 * ACLCUR_IDX_INVAL when there is none. */
aclcur_idx_t	aclcur_term_after_term_idx(h_aclspv_ctx_t h_ctx);

#endif
