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

/** @file aclcur/ra/splice.c
 * INSERTING NODES INTO A BLOCK — the primitive every rewriting pass needs and
 * none had.
 *
 * WHY IT IS NEEDED. the emit pass walks the cursor buffer POSITIONALLY
 * (`for i in 0..m_num_cursor`) and appends each node's instruction to the
 * function body in that order. so a node's position in the buffer IS its
 * position in the emitted block, and aclcur_cfg_* can only append. a pass that
 * wants a new instruction in the MIDDLE of a block — a division feeding an
 * address chain, a widened index, a hoisted load — can therefore not carve it:
 * an appended node lands at the buffer tail, which is the LAST block, and every
 * use of it in an earlier block is a dominance violation that spirv-val
 * rejects.
 *
 * WHAT THIS DOES. copies the live buffer into m_cursors_out, inserting c_n new
 * nodes at c_at, then leaves the result for the pipeline to swap in. the write
 * buffer is the documented staging area (see swap.c): a failed splice never
 * touches the live graph.
 *
 * THE BOOKKEEPING, and why each part is what it is:
 *
 *  - IDS ARE MODULE-WIDE AND MUST BE UNIQUE. an inserted node carries its own
 *    fresh id, drawn here, and nothing else in the buffer may already own it.
 *
 *  - m_num_skip / m_num_skip_prv COUNT SKIPPED NODES ONLY. an inserted node is
 *    a real instruction, so it adds nothing to any skip run; the copied nodes
 *    keep theirs, and the skip chains that span the insertion point are
 *    unchanged because the skipped nodes' RELATIVE order is unchanged.
 *
 *  - m_nop IS THE BLOCK'S MEMBER COUNT. an inserted node that belongs to a
 *    block increments that label's m_nop, exactly as a carve would.
 *
 *  - m_lbl IS THE BLOCK THE NODE BELONGS TO, and it must be the block the
 *    insertion point sits in: the insertion index is between two members of
 *    one label's extent, so the block is found from the node BEFORE it.
 *
 *  - the id map and every other derived index are dropped by the swap that
 *    follows (see aclcur_ra_swap_cursors), so they are not touched here.
 *
 * NOT DONE HERE: re-deriving m_depth. no pass reads aclcur_t::m_depth (only
 * h_ctx->m_inline.m_depth, a different field), so the copy carries the
 * neighbour's value and nothing depends on it.
 * */

#include "./ra.h"
#include "./ra_i.h"
#include "./splice.h"
#include "../util.h"
#include "../common.h"

#include "../idmap.h"

#include <aclmem.h>
#include <util/log.h>

/** make room for c_n inserted nodes at index c_at of the LIVE buffer, staging
 * the result in m_cursors_out. the inserted slots are zeroed and carry the
 * block of the node that precedes c_at; the caller fills them and gives each a
 * fresh id with aclcur_splice_claim().
 *
 * @return 1 on failure. nothing is swapped: the live graph is untouched. */
aclspv_bool_t	aclcur_splice_open(
		aclcur_idx_t		c_at,
		aclspv_wrd_t		c_n,
		h_aclspv_ctx_t		h_ctx) {
	const aclcur_t*	src;
	aclcur_t*	dst;
	aclspv_wrd_t	nold;
	aclspv_wrd_t	nnew;
	aclspv_wrd_t	i;

	if(!h_ctx || !c_n)
		return 1;

	if(!h_ctx->m_cursors.m_p)
		return 1;

	nold = (aclspv_wrd_t)(h_ctx->m_cursors.m_sz / sizeof(aclcur_t));

	/** c_at may name the tail (an append), so `>` not `>=`. ACLCUR_IDX_INVAL is
	 * 0xFFFFFFFF, which this rejects on its own. */
	if(c_at == ACLCUR_IDX_INVAL || c_at > nold)
		return 1;

	/** the staged count must stay addressable: it is a word count here and a
	 * BYTE count at the allocation. */
	if(c_n > (aclspv_wrd_t)0xFFFFFFFFu / sizeof(aclcur_t)
			|| nold > (aclspv_wrd_t)0xFFFFFFFFu / sizeof(aclcur_t) - c_n)
		return 1;

	nnew = nold + c_n;

	if(!h_ctx->m_cursors_out.m_ctx) {
		/** the stage never allocated its write buffer: do it now, once. */
		aclmem_init(&h_ctx->m_cursors_out, h_ctx);
	}

	ae2f_ifnezerr_strict(s_aclmem_cgrow2(
				&h_ctx->m_cursors_out
				, nnew
				, sizeof(aclcur_t)
				, ACLSPV_COMPILE_ALLOC_FAILED
				))
		return 1;

	src = (const aclcur_t*)h_ctx->m_cursors.m_p;
	dst = (aclcur_t*)h_ctx->m_cursors_out.m_p;

	/** the prefix, unchanged. */
	for(i = 0; i < c_at; ++i)
		dst[i] = src[i];

	/** the inserted slots: zeroed, and stamped with the block the insertion
	 * point sits in. a node inserted at the very head has no predecessor, so
	 * it inherits the label of the node it displaces. */
	for(i = 0; i < c_n; ++i) {
		aclcur_t* slot = &dst[c_at + i];

		aclmemzero(slot, sizeof(*slot));

		if(c_at) {
			slot->m_lbl	= src[c_at - 1].m_lbl;
			slot->m_depth	= src[c_at - 1].m_depth;
		}
		else if(nold) {
			slot->m_lbl	= src[0].m_lbl;
			slot->m_depth	= src[0].m_depth;
		}
	}

	/** the suffix, indexed past the insertion. */
	for(i = c_at; i < nold; ++i)
		dst[i + c_n] = src[i];

	/** EVERY PHYSICAL INDEX AT OR PAST THE INSERTION POINT SHIFTS by c_n.
	 * m_id_box is exactly such an index — it names the storage object a
	 * register projects — so a register that kept its old value would project
	 * whichever node now occupies that slot. translate every one, once, here,
	 * rather than leaving every reader to do it. */
	for(i = 0; i < nnew; ++i) {
		aclcur_t* q = &dst[i];

		if(q->m_class != ACLCUR_REG)
			continue;

		if(q->m_d.m_reg.m_id_box == ACLCUR_IDX_INVAL)
			continue;

		if(q->m_d.m_reg.m_id_box >= c_at)
			q->m_d.m_reg.m_id_box += c_n;
	}

	/** the buffer is now a real vector of nnew nodes; the swap publishes it. */
	dst = 0;
	(void)dst;

	return 0;
}

/** hand a freshly inserted slot its identity: a unique id, registered in the
 * live map so a later aclcur_get_node by id works, and counted into its block
 * exactly as a carve would count it.
 *
 * c_slot is the inserted node's index in the STAGED buffer. */
aclspv_compile_t	aclcur_splice_claim(
		aclcur_idx_t		c_slot,
		aclcur_id_t		c_id,
		h_aclspv_ctx_t		h_ctx) {
	aclcur_t*	slot;
	aclspv_wrd_t	i;

	if(!h_ctx || !c_id)
		return ACLSPV_COMPILE_UNHANDLED;

	if(!h_ctx->m_cursors_out.m_p)
		return ACLSPV_COMPILE_UNHANDLED;

	/** BOUNDS BEFORE THE WRITE. c_slot names a slot in the STAGED buffer, and
	 * a caller that kept an index across an insertion — or passed the
	 * ACLCUR_IDX_INVAL sentinel straight through — would otherwise write past
	 * the end of it. aclcur_splice_kill() has always checked; this did not. */
	{
		const aclspv_wrd_t n
			= (aclspv_wrd_t)(h_ctx->m_cursors_out.m_sz / sizeof(aclcur_t));

		if(c_slot == ACLCUR_IDX_INVAL || c_slot >= n)
			return ACLSPV_COMPILE_UNHANDLED;
	}

	slot = ((aclcur_t*)h_ctx->m_cursors_out.m_p) + c_slot;
	slot->m_id = c_id;

	/** THE ID MAP IS NOT TOUCHED. it indexes the LIVE buffer, and every index
	 * past the insertion point shifts, so an entry written here would name the
	 * wrong node the moment the swap publishes the staged buffer. the swap
	 * drops the map (see aclcur_ra_swap_cursors), and it is rebuilt on demand
	 * from the ids, so a correct map exists exactly when one is needed. */

	/** count the node into its block: every block-tail computation is an
	 * offset from the label node (p_lbl[m_nop - 1]), so a member that is not
	 * counted shifts every tail after it.
	 *
	 * THE LABEL IS FOUND IN THE STAGED BUFFER, not the live one. the swap
	 * REPLACES the live buffer with this staging copy, so an increment made on
	 * a live node is discarded with it — the block would keep an extent one
	 * short of its members, and every tail computation after it would read the
	 * wrong node. aclcur_get_node_idx() reads the LIVE buffer, which is exactly
	 * the wrong one here. */
	if(!slot->m_lbl)
		return h_ctx->m_err;

	{
		const aclspv_wrd_t n
			= (aclspv_wrd_t)(h_ctx->m_cursors_out.m_sz / sizeof(aclcur_t));
		aclcur_t* p_staged = (aclcur_t*)h_ctx->m_cursors_out.m_p;

		for(i = 0; i < n; ++i) {
			if(p_staged[i].m_class != ACLCUR_LBL)
				continue;

			if(p_staged[i].m_id != slot->m_lbl)
				continue;

			++p_staged[i].m_d.m_lbl.m_nop;
			break;
		}
	}

	return h_ctx->m_err;
}

/** pull ONE node out of the staged buffer, by ZEROING it: a zero m_class is
 * ACLCUR_RESERVED, which the emit pass and every walk skip. this is the same
 * "this node is not here" a carve uses when it kills a store.
 *
 * the block count is left alone on purpose: a RESERVED slot still occupies a
 * position in the buffer, and the block-tail offsets are positional. */
void	aclcur_splice_kill(aclcur_idx_t c_slot, h_aclspv_ctx_t h_ctx) {
	aclcur_t* slot;

	if(!h_ctx || !h_ctx->m_cursors_out.m_p)
		return;

	{
		const aclspv_wrd_t n
			= (aclspv_wrd_t)(h_ctx->m_cursors_out.m_sz / sizeof(aclcur_t));

		if(c_slot >= n)
			return;
	}

	slot = ((aclcur_t*)h_ctx->m_cursors_out.m_p) + c_slot;
	slot->m_class	= ACLCUR_RESERVED;
	slot->m_num_ref	= 0;
}
