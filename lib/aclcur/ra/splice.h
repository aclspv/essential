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

/** @file aclcur/ra/splice.h
 * inserting and removing nodes in a block: the primitive a rewriting pass
 * needs and the carve cannot provide.
 *
 * ON READING A CALL RESULT. this layer's creators return an ID (non-zero on
 * success, 0 on failure), and the house idiom is
 *
 *     ae2f_ifezerr(id = aclcur_cfg_node(0, h_ctx))
 *             return 0;
 *
 * which expands to `if(__builtin_expect((long)(!(id = ...)), 0))` — `if(!result)`
 * with the error edge marked unlikely. a bare `if(call())` therefore has the
 * branches BACK TO FRONT. use the macro; it is not decoration.
 *
 * the emit pass walks the cursor buffer POSITIONALLY, so a node's index IS its
 * position in the emitted block. aclcur_cfg_* only appends, which puts a new
 * instruction in the LAST block — and any use of it in an earlier block is a
 * dominance violation. this stages a reordered copy in m_cursors_out instead;
 * the pipeline swaps it in (see aclcur_ra_pass_t::m_rewrites).
 *
 * the sequence a pass follows:
 *
 *     if(aclcur_splice_open(c_at, c_n, h_ctx))            fail
 *     ... fill the c_n staged slots (indexed c_at .. c_at+c_n-1) ...
 *     aclcur_splice_claim(c_at + i, fresh_id, h_ctx)      per inserted node
 *
 * and then the pipeline swaps. nothing is live until that swap, so a failed
 * splice leaves the graph exactly as it was.
 * */

#ifndef	aclcur_ra_splice_h
#define aclcur_ra_splice_h

#include <aclspv.h>
#include <aclcur.h>

/** stage the live buffer into m_cursors_out with c_n zeroed slots opened at
 * c_at. each slot is stamped with the block the insertion point sits in.
 *
 * @return 1 on failure (nothing staged, live graph untouched).
 *
 * REQUIRES: the pass must have declared m_rewrites, so the pipeline swaps the
 * staged buffer in. */
aclspv_bool_t	aclcur_splice_open(
		aclcur_idx_t		c_at,
		aclspv_wrd_t		c_n,
		h_aclspv_ctx_t		h_ctx);

/** give the staged slot at c_slot its id, and count it into its block (a block
 * member that is not counted shifts every block-tail computation after it).
 *
 * the id map is NOT touched: it indexes the live buffer, whose indices all
 * shift past the insertion point, and the swap drops it anyway. */
aclspv_compile_t	aclcur_splice_claim(
		aclcur_idx_t		c_slot,
		aclspv_id_t		c_id,
		h_aclspv_ctx_t		h_ctx);

/** remove the staged node at c_slot by zeroing its class, which is
 * ACLCUR_RESERVED — the same "this node is not here" a carve uses when it
 * kills a store, and the same state the emit pass and every walk skip.
 *
 * the slot keeps its POSITION: block-tail offsets are positional, so the node
 * must not move, only stop counting as anything. */
void	aclcur_splice_kill(aclcur_idx_t c_slot, h_aclspv_ctx_t h_ctx);

#endif
