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
 * See the LICENSE file, including LLVM Exceptions.
 */

/** @file aclcur/lbl/dom.h
 *
 * dominance over the carved CFG, computed once per graph.
 *
 * WHY. "is this block in a cycle" (aclcur_lbl_in_cycle) and "can A reach B"
 * (aclcur_lbl_is_reachable) each cost a depth-first walk per query, so a pass
 * that asks once per block is O(V^2). both are questions the dominator tree
 * answers without walking, so it is computed once and read from the bundle.
 *
 * SCOPE. this provides the tree only: reverse post-order and the immediate
 * dominator. natural loops, the emit-liveness predicate and the rewiring of
 * the existing reachability queries are separate steps and are deliberately
 * not here — the tree is what they all need, and it has to be verifiable on
 * its own before anything depends on it.
 *
 * VALIDITY. the bundle describes the graph it was built from. a carve appends
 * blocks and edges, so aclcur_dom_ready() compares the cursor count it was
 * built at and reports when the answer is stale. a query on a stale or absent
 * bundle answers "unknown" and never a wrong answer.
 * */

#ifndef	aclcur_lbl_dom_h
#define	aclcur_lbl_dom_h

#include "./id.h"
#include "../class.h"

/** "no such block". */
#define	ACLCUR_DOM_NIL	0xFFFFFFFFu

/** one block, addressed by its position in the analysis' dense block index. */
typedef struct aclcur_dom_blk {
	/** the block's label id. */
	aclcur_lblid_t	m_id;

	/** reverse post-order number; a dominator always has a SMALLER number
	 * than the blocks it dominates. ACLCUR_DOM_NIL when the root does not
	 * reach the block (it then emits nothing and is not analysed). */
	aclspv_wrd_t	m_rpo;

	/** the immediate dominator's label id; 0 for the root, and for a block
	 * no dominator was found for. */
	aclcur_lblid_t	m_idom;

	/** the block is inside a cycle. now EXACT for a reducible graph: the loop
	 * is the set of blocks the header dominates, so the header, every body
	 * block and the latch are members and the exit is not. see
	 * aclcur_dom_in_cycle. */
	aclspv_bool_t	m_cycle;

	/** the header of the INNERMOST natural loop this block belongs to, as a
	 * label id; 0 when the block is in no loop. */
	aclcur_lblid_t	m_loop;
} aclcur_dom_blk_t;

/** the analysis as a PIPELINE PASS: build the bundle for the current graph
 * and report only whether the pass itself failed.
 *
 * aclspv_compile_t is what aclcur_ra_pass_t::m_run returns, and this is the
 * adapter that lets the analysis sit in the pass table beside the
 * transformations. it differs from aclcur_dom_build on one point, on purpose:
 * a graph with no blocks is NOT an error here (there is nothing to analyse and
 * the queries answer "unknown" without a bundle), whereas an allocation
 * failure IS reported, so the driver can surface it instead of a later query
 * silently taking the slow path.
 *
 * idempotent while the graph is unchanged, like aclcur_dom_build. */
aclspv_compile_t aclcur_dom_pass(h_aclspv_ctx_t h_ctx);

/** build (or rebuild) the analysis for the current cursor graph.
 *
 * idempotent while the graph is unchanged. returns the number of blocks
 * analysed, or 0 when the graph has no blocks or the build could not
 * allocate. */
aclspv_wrd_t aclcur_dom_build(h_aclspv_ctx_t h_ctx);

/** release the bundle. safe on a context that has none. */
void aclcur_dom_free(h_aclspv_ctx_t h_ctx);

/** does the bundle describe the current cursor buffer? */
aclspv_bool_t aclcur_dom_ready(const x_aclspv_ctx* ae2f_restrict h_ctx);

/** the record for c_lbl, or 0 when it is not an analysed block of a current
 * bundle. */
const aclcur_dom_blk_t* aclcur_dom_find(
		aclcur_lblid_t		c_lbl,
		const x_aclspv_ctx*	ae2f_restrict h_ctx
		);

/** is c_lbl inside a cycle (a loop block: header, body or latch)?
 *
 * EXACT for a reducible graph — which is what the carve produces, since it
 * only ever emits structured control flow. a natural loop is the set of
 * blocks its header dominates THAT ALSO REACH THE LATCH.
 *
 * both halves are required, and dominance alone is not enough: in
 * `h -> b, h -> x, b -> h` the exit `x` is reached from `h`, so `h` dominates
 * it exactly as it dominates the body `b`. what separates them is that `x`
 * never leads back to the latch. a caller may therefore treat false as "in no
 * loop", not merely as "not proven".
 *
 * false is ALSO returned when the block is unknown or the bundle is not
 * current — check aclcur_dom_ready() when that distinction matters. */
aclspv_bool_t aclcur_dom_in_cycle(
		aclcur_lblid_t		c_lbl,
		h_aclspv_ctx_t		h_ctx
		);

/** the header of the innermost natural loop c_lbl belongs to, or 0 when it is
 * in no loop (or unknown / no current bundle). a block nested in two loops
 * answers with the inner one. */
aclcur_lblid_t aclcur_dom_loop_header(
		aclcur_lblid_t		c_lbl,
		h_aclspv_ctx_t		h_ctx
		);

/** does c_a dominate c_b? a block dominates itself. false when either is
 * unknown. */
aclspv_bool_t aclcur_dom_dominates(
		aclcur_lblid_t		c_a,
		aclcur_lblid_t		c_b,
		h_aclspv_ctx_t		h_ctx
		);

#endif
