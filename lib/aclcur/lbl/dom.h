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
	aclspv_id_t	m_id;

	/** reverse post-order number; a dominator always has a SMALLER number
	 * than the blocks it dominates. ACLCUR_DOM_NIL when the root does not
	 * reach the block (it then emits nothing and is not analysed). */
	aclspv_wrd_t	m_rpo;

	/** the immediate dominator's label id; 0 for the root, and for a block
	 * no dominator was found for. */
	aclspv_id_t	m_idom;

	/** the block is PROVEN to be inside a cycle — an end of a back edge (a
	 * loop header or latch). see aclcur_dom_in_cycle for why the rest of a
	 * loop body is not decided here. */
	aclspv_bool_t	m_cycle;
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

/** is c_lbl PROVEN to be inside a cycle?
 *
 * the flags decide the two ends of every back edge — the loop header and the
 * latch — because dominance settles those without a walk. a block in between
 * (the rest of the body) and a block outside the loop both answer false here:
 * telling them apart needs reachability, which the tree does not carry.
 *
 * so this is NOT a drop-in for aclcur_lbl_in_cycle, whose true answer is
 * exact. it is the cheap sufficient half: a caller that may skip work when
 * this says true, and must otherwise fall back to the walk, is correct. a
 * caller that treats false as "definitely not in a cycle" is not. */
aclspv_bool_t aclcur_dom_in_cycle(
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
