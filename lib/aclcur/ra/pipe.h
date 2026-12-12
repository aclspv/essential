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

/** @file aclcur_ra_pipe_h
 * the pass pipeline over the register-allocation bundle.
 *
 * the stage is a sequence of passes sharing one bundle, in the shape an LLVM
 * pass manager has: an analysis pass produces a result, transformation passes
 * consume it, and a transformation that changes the graph marks the analysis
 * stale. re-analysis is LAZY — a stale bundle is rebuilt on the first query
 * that needs it, so N mutating passes cost one analysis unless a query
 * interleaves.
 *
 * adding a pass is one row in the table at the bottom of this header; the
 * driver owns the invalidate/re-analyze cycle, so no pass has to know where it
 * sits in the order.
 * */

#ifndef	aclcur_ra_pipe_h
#define aclcur_ra_pipe_h

#include <aclspv.h>

/** one pipeline pass.
 *
 * m_mutates: the pass changes what the graph MEANS (kills or rewrites nodes),
 * so the bundle must be considered stale afterwards. a read-only pass leaves
 * it clear.
 *
 * m_rewrites: the pass replaces the cursor buffer itself (adds or removes
 * nodes), so the caller swaps m_cursors with m_cursors_out after it returns
 * and drops every derived index. clear for a pass that only edits node fields
 * in place.
 *
 * m_flag: the ACLSPV_CTX_FLAG0_ bit that enables this pass, or 0 for one that
 * always runs. a row declares its own gate rather than inheriting the
 * driver's, so an analysis and the transformation stage built on it can be
 * switched independently. */
typedef struct aclcur_ra_pass {
	const char*		m_name;

	/** the pass changes graph semantics: invalidate the bundle. */
	aclspv_bool_t		m_mutates;

	/** the pass rewrote the cursor buffer: swap and drop derived caches. */
	aclspv_bool_t		m_rewrites;

	/** ACLSPV_CTX_FLAG0_ gate, or 0 for "always run". */
	aclspv_wrd_t		m_flag;

	aclspv_compile_t	(*m_run)(h_aclspv_ctx_t h_ctx);
} aclcur_ra_pass_t;

/** run a null-terminated pass table in order, skipping a row whose m_flag is
 * clear. the FIRST failure stops the run and is returned.
 *
 * the mutates / rewrites bookkeeping is the caller's, because it is defined
 * against the register-allocation bundle: a table of pure analyses has no
 * bundle to invalidate, and a table of transformations needs the swap after
 * every rewriting row. this function therefore only decides WHICH rows run
 * and in what order. */
aclspv_compile_t	aclcur_pass_run_all(
		const aclcur_ra_pass_t*		passes,
		h_aclspv_ctx_t			h_ctx
		);

#endif
