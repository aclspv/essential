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

#include "./load.h"
#include "./load/get.h"
#include <aclctx/err.h>
#include <acldiag/loc.h>
#include "./util.h"

#include "./lbl.h"
#include "./common.h"
#include "./reg.h"
#include "./vtrack.h"
#include "./ssa.h"

#include <ae2f/pat/dbg.h>
#include <util/log.h>

#include <aclty.h>
#include <aclemit/inline.h>

/* ================================================================== */
/* SSA value flow for non-explicit accesses.                          */
/*                                                                    */
/* a non-explicit load is a read of the register's *value* in the     */
/* control flow, not of its storage. the value on entry to a block    */
/* is: the last store inside the block, else the value of its         */
/* (single) predecessor's exit, else a phi over the predecessor       */
/* exits when they diverge, else the interface seed (the ordinary     */
/* OpLoad in the root block). stores along the way are pure SSA       */
/* definitions: they emit no OpStore; the phi chains emit one OpPhi   */
/* at the head of their block (see emit.c).                           */
/* ================================================================== */

/** marker: no single SSA value exists (root seed / unresolved cycle):
 * keep the ordinary memory load. */
#define	ACLCUR_SSA_NONE		((aclspv_id_t)0xFFFFFFFE)

/** per-label predecessor cache entry. the label node keeps the slot index in
 * m_d.m_lbl.m_pred_slot; the slot is filled lazily and incrementally: it
 * scans only the branch nodes appended since its watermark.
 *
 * the predecessor ids themselves live in h_ctx->m_ssa_pred_blk, one block of
 * m_ssa_pred_cap entries per slot, so the per-block capacity is a runtime
 * value and a block with more predecessors simply pushes it up. a slot whose
 * id list predates the current capacity is rebuilt on its next fill (the
 * edge set is append-only, so the replay is exact). m_num never exceeds
 * m_ssa_pred_cap. */
struct s_ssa_pred_slot {
	aclspv_id_t	m_lbl;
	aclspv_wrd_t	m_watermark;
	aclspv_wrd_t	m_num;
	/** capacity the slot's id list was laid out with. */
	aclspv_wrd_t	m_cap;
};

/** first capacity of a block's predecessor list; doubled on overflow. */
#define	ACLCUR_SSA_PRED_CAP0	64

/** s_ssa_preds' c_frame value for "no copy, serve the slot directly". */
#define	S_SSA_PRED_NOSCRATCH	((aclspv_wrd_t)0xFFFFFFFFu)

/** the predecessor-copy block of frame c_frame. read it through this: the
 * scratch is growable, so a recursion into another frame may move it while
 * the caller is still iterating. */
static ae2f_inline_f aclspv_id_t* s_ssa_pred_copy(
		aclspv_wrd_t c_frame,
		h_aclspv_ctx_t h_ctx
		) {
	return &((aclspv_id_t* ae2f_restrict)h_ctx->m_ssa_preds.m_p)
		[c_frame * h_ctx->m_ssa_preds_cap];
}

/** reserve a frame of the predecessor-copy scratch for one call site that
 * keeps iterating the list across a recursion. every reservation made while
 * a query runs is unique, so nested walks never share a block (a recursion's
 * own frames are simply later ones); the counter is rolled back at each
 * resolution root. */
static aclspv_wrd_t s_ssa_pred_frame(h_aclspv_ctx_t h_ctx) {
	const aclspv_wrd_t c = h_ctx->m_ssa_preds_num;

	(void)++h_ctx->m_ssa_preds_num;
	return c;
}

/** make room for c_num ids in the predecessor-copy scratch at frame c_frame.
 *
 * the frame stride only ever grows, and widening it moves every live copy, so
 * the copies already on the stack are relocated into their new blocks. they
 * sit at frames [0, m_ssa_preds_num), which is exactly the set of callers
 * that may still be walking one; a frame's copy never exceeds the stride of
 * the moment it was taken, so the relocation is bounded by the old stride.
 *
 * returns 0 when the allocation failed. */
static aclspv_bool_t s_ssa_pred_copy_space(
		aclspv_wrd_t c_frame,
		aclspv_wrd_t c_num,
		h_aclspv_ctx_t h_ctx
		) {
	aclspv_wrd_t c_cap = h_ctx->m_ssa_preds_cap;

	if(c_num > c_cap) {
		const aclspv_wrd_t c_old = c_cap;

		c_cap = c_cap ? c_cap : ACLCUR_SSA_PRED_CAP0;

		while(c_cap < c_num) {
			const aclspv_wrd_t c_neo = c_cap * 2u;

			if(c_neo <= c_cap)
				return 0;
			c_cap = c_neo;
		}

		if(c_cap > (aclspv_wrd_t)0xFFFFFFFFu / 2u)
			return 0;

		if((h_ctx->m_ssa_preds_num + 1u)
				> (aclspv_wrd_t)0xFFFFFFFFu / c_cap)
			return 0;

		h_ctx->m_ssa_preds_cap = c_cap;

		if(s_aclmem_cgrow2(
					&h_ctx->m_ssa_preds
					, h_ctx->m_ssa_preds_num * c_cap
					, sizeof(aclspv_id_t)
					, ACLSPV_COMPILE_ALLOC_FAILED))
			return 0;

		/** widen from the LAST frame down, so a frame never overwrites a
		 * block another frame has yet to be moved out of. */
		{
			aclspv_wrd_t f;

			for(f = h_ctx->m_ssa_preds_num; f --> 0; ) {
				aclspv_id_t* ae2f_restrict dst = s_ssa_pred_copy(f, h_ctx);
				aclspv_id_t* ae2f_restrict src =
					(aclspv_id_t* ae2f_restrict)h_ctx->m_ssa_preds.m_p + f * c_old;
				aclspv_wrd_t i;

				for(i = 0; i < c_old; ++i)
					dst[i] = src[i];
			}
		}
	}

	if(c_frame >= (aclspv_wrd_t)0xFFFFFFFFu / h_ctx->m_ssa_preds_cap)
		return 0;

	return (aclspv_bool_t)!s_aclmem_cgrow2(
			&h_ctx->m_ssa_preds
			, (c_frame + 1u) * h_ctx->m_ssa_preds_cap
			, sizeof(aclspv_id_t)
			, ACLSPV_COMPILE_ALLOC_FAILED);
}

/** (reg, lbl) -> value-flow phi chain head. one entry per chain, so the
 * phi-reuse scan and s_ssa_loop_head do not scan the whole cursor buffer. */
struct s_ssa_phi_rec {
	aclspv_id_t	m_reg;
	aclspv_id_t	m_lbl;
	aclspv_id_t	m_head;
	aclspv_bool_t	m_auth;
};

static aclspv_bool_t	s_ssa_phi_note(
		aclspv_id_t c_reg,
		aclspv_id_t c_lbl,
		aclspv_id_t c_head,
		aclspv_bool_t c_auth,
		h_aclspv_ctx_t h_ctx
		) {
	struct s_ssa_phi_rec* ae2f_restrict rec;

	ae2f_ifnezerr(s_aclmem_cgrow2(
				&h_ctx->m_ssa_phi.m_slot
				, h_ctx->m_ssa_phi.m_num + 1
				, sizeof(struct s_ssa_phi_rec)
				, ACLSPV_COMPILE_ALLOC_FAILED
				))
		return 1;

	rec = &((struct s_ssa_phi_rec* ae2f_restrict)
			h_ctx->m_ssa_phi.m_slot.m_p)[h_ctx->m_ssa_phi.m_num];
	rec->m_reg	= c_reg;
	rec->m_lbl	= c_lbl;
	rec->m_head	= c_head;
	rec->m_auth	= c_auth;
	(void)++h_ctx->m_ssa_phi.m_num;
	return 0;
}

static aclspv_id_t	s_ssa_phi_find(
		aclspv_id_t c_reg,
		aclspv_id_t c_lbl,
		aclspv_bool_t c_auth,
		h_aclspv_ctx_t h_ctx
		) {
	const struct s_ssa_phi_rec* ae2f_restrict rec =
		(const struct s_ssa_phi_rec* ae2f_restrict)h_ctx->m_ssa_phi.m_slot.m_p;
	aclspv_wrd_t i;

	for(i = 0; i < h_ctx->m_ssa_phi.m_num; ++i) {
		if(rec[i].m_reg == c_reg
				&& rec[i].m_lbl == c_lbl
				&& rec[i].m_auth == c_auth)
			return rec[i].m_head;
	}

	return 0;
}

/** memoised entry result: (reg, lbl) -> value id. open addressing over a
 * power-of-two slot array (key (0,0) = empty).
 *
 * a positive result (a value id) is kept across queries. ACLCUR_SSA_NONE is
 * memoised only for the lifetime of one resolution query: the graph is not
 * mutated while the query runs, but a later store or branch can turn NONE
 * into a value, so it is tagged with the query generation (m_ssa_qgen) and
 * rejected once that generation moves on. */
struct s_ssa_entry_slot {
	aclspv_id_t	m_reg;
	aclspv_id_t	m_lbl;
	aclspv_id_t	m_val;
	aclspv_wrd_t	m_gen;
};

#define	S_SSA_ENTRY_CAP0	16u

static aclspv_wrd_t	s_ssa_entry_hash(aclspv_id_t c_reg, aclspv_id_t c_lbl) {
	aclspv_wrd_t x = c_reg ^ (c_lbl * 0x9e3779b9u);

	x ^= x >> 16;
	x *= 0x85ebca6bu;
	x ^= x >> 13;
	return x;
}

static void	s_ssa_entry_grow(h_aclspv_ctx_t h_ctx, aclspv_wrd_t c_cap) {
	x_aclspv_vec tmp;
	const aclspv_wrd_t old_cap = h_ctx->m_ssa_entry.m_cap;
	struct s_ssa_entry_slot* ae2f_restrict old =
		(struct s_ssa_entry_slot* ae2f_restrict)h_ctx->m_ssa_entry.m_slot.m_p;
	struct s_ssa_entry_slot* ae2f_restrict neo;
	aclspv_wrd_t i;

	aclmem_init(&tmp, h_ctx);
	ae2f_ifnezerr(s_aclmem_cgrow2(
				&tmp
				, c_cap
				, sizeof(struct s_ssa_entry_slot)
				, ACLSPV_COMPILE_ALLOC_FAILED
				)) {
		aclmem_fini(&tmp);
		return;
	}

	neo = (struct s_ssa_entry_slot* ae2f_restrict)tmp.m_p;
	aclmemzero(neo, (aclspv_wrd_t)(c_cap * sizeof(struct s_ssa_entry_slot)));

	for(i = 0; i < old_cap; ++i) {
		if(old[i].m_reg || old[i].m_lbl) {
			aclspv_wrd_t idx = s_ssa_entry_hash(old[i].m_reg, old[i].m_lbl) & (c_cap - 1u);

			while(neo[idx].m_reg || neo[idx].m_lbl)
				idx = (idx + 1u) & (c_cap - 1u);
			neo[idx] = old[i];
		}
	}

	aclmem_fini(&h_ctx->m_ssa_entry.m_slot);
	h_ctx->m_ssa_entry.m_slot	= tmp;
	h_ctx->m_ssa_entry.m_cap	= c_cap;
}

static aclspv_id_t	s_ssa_entry_find(
		aclspv_id_t c_reg,
		aclspv_id_t c_lbl,
		h_aclspv_ctx_t h_ctx
		) {
	struct s_ssa_entry_slot* ae2f_restrict neo;
	aclspv_wrd_t cap = h_ctx->m_ssa_entry.m_cap;
	aclspv_wrd_t idx;
	aclspv_wrd_t probe = 0;

	ae2f_ifezerr(cap)	return 0;

	neo = (struct s_ssa_entry_slot* ae2f_restrict)h_ctx->m_ssa_entry.m_slot.m_p;
	idx = s_ssa_entry_hash(c_reg, c_lbl) & (cap - 1u);

	for(;;) {
		if(!neo[idx].m_reg && !neo[idx].m_lbl)
			return 0;
		if(neo[idx].m_reg == c_reg && neo[idx].m_lbl == c_lbl) {
			/** a memoised NONE is query-scoped: outside its query it may
			 * already be stale (a store or branch carved after it). */
			if(neo[idx].m_val == ACLCUR_SSA_NONE
					&& neo[idx].m_gen != h_ctx->m_ssa_qgen)
				return 0;

			return neo[idx].m_val;
		}
		idx = (idx + 1u) & (cap - 1u);
		ae2f_ifnezerr_strict(++probe >= cap)
			return 0;
	}
}

static void	s_ssa_entry_note(
		aclspv_id_t c_reg,
		aclspv_id_t c_lbl,
		aclspv_id_t c_val,
		h_aclspv_ctx_t h_ctx
		) {
	struct s_ssa_entry_slot* ae2f_restrict neo;
	aclspv_wrd_t cap;
	aclspv_wrd_t idx;
	aclspv_wrd_t probe = 0;

	ae2f_ifezerr(c_val)	return;

	cap = h_ctx->m_ssa_entry.m_cap;
	ae2f_ifezerr(cap) {
		s_ssa_entry_grow(h_ctx, S_SSA_ENTRY_CAP0);
		cap = h_ctx->m_ssa_entry.m_cap;
	}

	neo = (struct s_ssa_entry_slot* ae2f_restrict)h_ctx->m_ssa_entry.m_slot.m_p;
	idx = s_ssa_entry_hash(c_reg, c_lbl) & (cap - 1u);

	for(;;) {
		if(!neo[idx].m_reg && !neo[idx].m_lbl)
			break;
		if(neo[idx].m_reg == c_reg && neo[idx].m_lbl == c_lbl) {
			neo[idx].m_val = c_val;
			neo[idx].m_gen = (c_val == ACLCUR_SSA_NONE)
				? h_ctx->m_ssa_qgen
				: 0;
			return;
		}
		idx = (idx + 1u) & (cap - 1u);
		ae2f_ifnezerr_strict(++probe >= cap)
			return;
	}

	neo[idx].m_reg	= c_reg;
	neo[idx].m_lbl	= c_lbl;
	neo[idx].m_val	= c_val;
	neo[idx].m_gen	= (c_val == ACLCUR_SSA_NONE)
		? h_ctx->m_ssa_qgen
		: 0;
	(void)++h_ctx->m_ssa_entry.m_num;

	if((h_ctx->m_ssa_entry.m_num * 2u) >= cap)
		s_ssa_entry_grow(h_ctx, cap * 2u);
}

/** has c_reg ever been the target of a store anywhere in this function?
 *
 * whole-buffer scan, the same shape as aclcur_get_node_store's per-block one.
 * the store node records the RESOLVED register (aclcur_store_reg resolves
 * before recording), which is what c_reg already is at the call site.
 *
 * this exists so the unassigned-value rejection does not inherit the
 * resolver's blind spots: it has two silent caps — a dead label and its own
 * depth bound — and every one of them reports "no value". (the predecessor
 * capacity was a third one until it became dynamic.) under
 * ACLSPV_CTX_FLAG0_ERROR_UNASSIGNED_VAL_USED that would turn a correctly
 * assigned variable into a hard error on a large or deep function. asking
 * whether a store exists at all is answerable regardless. */
static aclspv_bool_t	s_reg_ever_stored(
		aclspv_id_t	c_reg,
		h_aclspv_ctx_t	h_ctx
		) {
	aclspv_wrd_t i;

	for(i = h_ctx->m_num_cursor; i --> 0; ) {
		h_aclcur_t q = &s_get_buf(h_ctx)[i];

		if(	q->m_class == ACLCUR_STORE
			&&	q->m_d.m_store.m_reg == c_reg)
			return 1;
	}

	return 0;
}

static aclspv_id_t	s_ssa_entry_r(
		aclspv_id_t c_reg,
		aclspv_id_t c_lbl,
		aclspv_id_t c_root,
		h_aclspv_ctx_t h_ctx,
		aclspv_wrd_t c_depth
		);

/** head of the loop-header authoritative chain serving c_reg (0: none);
 * see the definition for why the chain, not the entry value, identifies
 * the register. */
static aclspv_id_t	s_ssa_loop_head(
		aclspv_id_t c_reg,
		aclspv_id_t c_lbl,
		h_aclspv_ctx_t h_ctx
		);

/** one resolved predecessor: the value it hands over (m_val) on the edge
 * from m_lbl. the resolution collects these in h_ctx->m_ssa_mslot, whose
 * length is therefore not a compile-time bound — a block's predecessor
 * count is whatever the carved graph says. */
struct s_ssa_kv {
	aclspv_id_t	m_val;
	aclspv_id_t	m_lbl;
};

/** the operand block of resolution frame c_fr: the frames are stacked in
 * h_ctx->m_ssa_mslot at m_ssa_mslot_cap entries each, so a recursion keeps
 * its own list. */
static ae2f_inline_f struct s_ssa_kv* s_ssa_kv_at(
		aclspv_wrd_t c_fr,
		aclspv_wrd_t c_i,
		h_aclspv_ctx_t h_ctx
		) {
	return &((struct s_ssa_kv* ae2f_restrict)h_ctx->m_ssa_mslot.m_p)
		[c_fr * h_ctx->m_ssa_mslot_cap + c_i];
}

/** create a value-flow phi chain for c_reg at c_lbl: one node per
 * (value, label) entry, marked ACLCUR_FLAG0_PHI_SELF (and, iff c_auth,
 * ACLCUR_FLAG0_PHI_AUTH so the post-carve carry fill completes its
 * back-edge operands). returns the chain head. */
static aclspv_id_t	s_ssa_chain_create(
		aclspv_id_t c_reg,
		aclspv_id_t c_lbl,
		h_aclspv_ctx_t h_ctx,
		const struct s_ssa_kv* ae2f_restrict r_kv,
		aclspv_wrd_t c_nv,
		aclspv_bool_t c_auth
		);

/** grow the predecessor arena so slot c_slot has its own block of c_cap
 * entries at the current stride. NULL on allocation failure (h_ctx is
 * already flagged). the other slots keep their ids: only the offset of a
 * block changes, never its content. */
static aclspv_id_t* s_ssa_pred_blk_get(
		aclspv_wrd_t c_slot,
		h_aclspv_ctx_t h_ctx
		) {
	aclspv_id_t* ae2f_restrict p;
	aclspv_wrd_t need;

	if(c_slot + 1 > (aclspv_wrd_t)0xFFFFFFFFu / h_ctx->m_ssa_pred_cap) {
		_aclctx_err(h_ctx, ACLSPV_COMPILE_IDX_OVERFLOW);
		return 0;
	}

	need = (c_slot + 1) * h_ctx->m_ssa_pred_cap * (aclspv_wrd_t)sizeof(aclspv_id_t);

	/** the arena is one block of ids per slot at the CURRENT stride. a
	 * slot re-laid out at a new stride moves, and its ids are re-derived,
	 * not copied, so a stale stride leaves nothing behind but wasted
	 * space: size the arena for the highest slot reached. */
	if(h_ctx->m_ssa_pred_blk.m_sz < need
			&& s_aclmem_cgrow2(
				&h_ctx->m_ssa_pred_blk
				, need
				, 1
				, ACLSPV_COMPILE_ALLOC_FAILED))
		return 0;

	p = (aclspv_id_t* ae2f_restrict)h_ctx->m_ssa_pred_blk.m_p;
	return p ? &p[c_slot * h_ctx->m_ssa_pred_cap] : 0;
}

/** append one predecessor to a cached pred slot, deduplicated.
 * 0 return: the arena could not be grown (h_ctx is flagged). */
static aclspv_bool_t	s_ssa_pred_add(
		aclspv_id_t		c_p,
		struct s_ssa_pred_slot* ae2f_restrict r_slot,
		aclspv_wrd_t		c_slot,
		h_aclspv_ctx_t		h_ctx
		) {
	aclspv_id_t* ae2f_restrict pd;
	aclspv_wrd_t j;

	if(!c_p)
		return 1;

	pd = s_ssa_pred_blk_get(c_slot, h_ctx);
	ae2f_ifezerr(pd)
		return 0;

	for(j = r_slot->m_num; j --> 0; )
		if(pd[j] == c_p)
			return 1;

	pd[r_slot->m_num] = c_p;
	(void)++r_slot->m_num;
	return 1;
}

/** immediate predecessors of c_lbl, deduplicated, in cursor order. the list
 * lives in the per-label slot cache (m_ssa_pred_cache / m_ssa_pred_blk) and
 * has no compile-time length.
 *
 * *p_pds receives the ids and *p_npd the count. with c_frame !=
 * S_SSA_PRED_NOSCRATCH the ids are first copied into that frame of the
 * m_ssa_preds scratch, for a caller that keeps iterating them across a
 * recursion (a refill may rebuild, and move, the slot it is reading). the
 * copy is read back through s_ssa_pred_copy(), never through a cached
 * pointer, because the scratch is growable too.
 *
 * returns 1 when the list is complete, 0 when the block has no predecessors
 * or the slot could not be built (the caller then treats the block as an
 * interface root and falls back to memory). */
static aclspv_bool_t	s_ssa_preds(
		aclspv_id_t c_lbl,
		aclspv_id_t** p_pds,
		aclspv_wrd_t* ae2f_restrict p_npd,
		aclspv_wrd_t c_frame,
		h_aclspv_ctx_t h_ctx
		) {
	h_aclcur_t pl = aclcur_get_node(c_lbl, h_ctx);
	struct s_ssa_pred_slot* ae2f_restrict slot;
	aclspv_id_t* ae2f_restrict pd;
	aclspv_wrd_t slot_idx;
	aclspv_wrd_t bi;

	*p_pds = 0;
	*p_npd = 0;

	ae2f_ifezerr(pl)
		return 0;
	ae2f_ifnezerr_strict(pl->m_class != ACLCUR_LBL)
		return 0;

	/** the arena is laid out lazily, at its first fill. */
	unless(h_ctx->m_ssa_pred_cap)
		h_ctx->m_ssa_pred_cap = ACLCUR_SSA_PRED_CAP0;

	slot_idx = pl->m_d.m_lbl.m_pred_slot;

	if(slot_idx == ACLCUR_IDX_INVAL
			|| slot_idx >= h_ctx->m_ssa_pred_cache.m_num) {
		slot_idx = h_ctx->m_ssa_pred_cache.m_num;

		ae2f_ifnezerr(s_aclmem_cgrow2(
					&h_ctx->m_ssa_pred_cache.m_slot
					, slot_idx + 1
					, sizeof(struct s_ssa_pred_slot)
					, ACLSPV_COMPILE_ALLOC_FAILED
					))
			return 0;

		(void)++h_ctx->m_ssa_pred_cache.m_num;

		/** the cache arena is not the cursor buffer: pl stays valid. */
		slot = &((struct s_ssa_pred_slot* ae2f_restrict)
				h_ctx->m_ssa_pred_cache.m_slot.m_p)[slot_idx];
		aclmemzero(slot, sizeof(*slot));

		slot->m_lbl		= c_lbl;
		slot->m_watermark	= 0;
		slot->m_num		= 0;
		slot->m_cap		= 0;
		pl->m_d.m_lbl.m_pred_slot	= slot_idx;
	} else {
		slot = &((struct s_ssa_pred_slot* ae2f_restrict)
				h_ctx->m_ssa_pred_cache.m_slot.m_p)[slot_idx];
	}

	/** a slot laid out at an older capacity: REBUILD it at the current one.
	 * the stride changed, so its ids are no longer at the offset this slot
	 * now occupies; the walk below is replayed from the start — the edge
	 * set is append-only, so the rebuild is exact. */
	if(slot->m_cap != h_ctx->m_ssa_pred_cap) {
		slot->m_cap		= h_ctx->m_ssa_pred_cap;
		slot->m_watermark	= 0;
		slot->m_num		= 0;
	}

	/** scan only the branch nodes appended since the last fill. */
	if(slot->m_watermark != h_ctx->m_ssa_branch.m_num) {
		const aclspv_wrd_t* ae2f_restrict branch =
			(const aclspv_wrd_t* ae2f_restrict)h_ctx->m_ssa_branch.m_idx.m_p;

		for(bi = slot->m_watermark; bi < h_ctx->m_ssa_branch.m_num; ++bi) {
			h_aclcur_t q = aclcur_get_node_idx(branch[bi], h_ctx);

			ae2f_ifezerr(q)
				continue;

			/** one block more than the list holds: re-lay the arena
			 * out one entry wider. every slot is rebuilt lazily at the
			 * new stride (m_cap check above), and the walk resumes
			 * from the start of this slot's scan. */
			if(slot->m_num >= h_ctx->m_ssa_pred_cap) {
				const aclspv_wrd_t c_neo = h_ctx->m_ssa_pred_cap * 2u;

				if(c_neo <= h_ctx->m_ssa_pred_cap
						|| c_neo > (aclspv_wrd_t)0xFFFFFFFFu / 2u) {
					_aclctx_err(h_ctx, ACLSPV_COMPILE_IDX_OVERFLOW);
					return 0;
				}

				h_ctx->m_ssa_pred_cap	= c_neo;
				slot->m_cap		= c_neo;
				slot->m_watermark	= 0;
				slot->m_num		= 0;
				bi			= 0;
				continue;
			}

			switch(q->m_class) {
				case ACLCUR_J:
					if(q->m_d.m_j.m_lbl == c_lbl)
						(void)s_ssa_pred_add(q->m_lbl, slot, slot_idx, h_ctx);
					break;

				case ACLCUR_JC:
					if(q->m_d.m_jc.m_lbl_true == c_lbl
							|| q->m_d.m_jc.m_lbl_false == c_lbl)
						(void)s_ssa_pred_add(q->m_lbl, slot, slot_idx, h_ctx);
					break;

				case ACLCUR_SW: {
					const aclspv_id_t p_blk = q->m_lbl;
					aclspv_wrd_t idx;

					/** the merge operand of the switch header is
					 * structural metadata, not a branch: only the default
					 * (when it is the merge itself) makes the header a real
					 * predecessor. */
					if(q->m_d.m_sw.m_default == c_lbl)
						(void)s_ssa_pred_add(p_blk, slot, slot_idx, h_ctx);

					idx = q->m_d.m_sw.m_cases_head;
					while(idx) {
						h_aclcur_t p_case = aclcur_get_node_idx(idx, h_ctx);

						if(!p_case || p_case->m_class != ACLCUR_SW_CASE)
							break;

						if(p_case->m_d.m_sw_case.m_lbl == c_lbl) {
							(void)s_ssa_pred_add(p_blk, slot, slot_idx, h_ctx);
							break;
						}

						idx = p_case->m_d.m_sw_case.m_nxt;
					}
					break;
				}

				default:
					break;
			}

			ae2f_ifnezerr(h_ctx->m_err)
				return 0;
		}

		slot->m_watermark = h_ctx->m_ssa_branch.m_num;
	}

	if(!slot->m_num)
		return 0;

	/** a caller that keeps iterating the list across a recursion takes a
	 * COPY: the recursion refills other slots, and a refill may rebuild
	 * (and move) the slot it is reading. the copies are stacked per frame
	 * in h_ctx->m_ssa_preds so nested walks do not share one, and the
	 * caller reads them back through s_ssa_pred_copy() — the copy arena is
	 * growable too, so it can move under the walk as well. */
	if(c_frame != S_SSA_PRED_NOSCRATCH) {
		aclspv_id_t* ae2f_restrict own;
		aclspv_wrd_t i;

		if(!s_ssa_pred_copy_space(c_frame, slot->m_num, h_ctx)) {
			_aclctx_err(h_ctx, ACLSPV_COMPILE_ALLOC_FAILED);
			return 0;
		}

		/** the copy space may have moved the slot arena: fetch after. */
		pd = s_ssa_pred_blk_get(slot_idx, h_ctx);
		ae2f_ifezerr(pd)
			return 0;

		own = s_ssa_pred_copy(c_frame, h_ctx);
		for(i = 0; i < slot->m_num; ++i)
			own[i] = pd[i];

		pd = own;
	} else {
		pd = s_ssa_pred_blk_get(slot_idx, h_ctx);
		ae2f_ifezerr(pd)
			return 0;
	}

	/** the slot's ids stay in fill order: the order the edges were carved
	 * in. the resolutions only key on the set, and the phi hoist emits
	 * inside the block the chain converges at, so no arrival order is
	 * positional. */
	*p_pds = pd;
	*p_npd = slot->m_num;
	return 1;
}

/** the label is emit-live: its instructions actually land in the binary.
 * the emission sweep powers off and skips every label whose reference
 * count cascades to zero. a label is dead with certainty when it has no
 * incoming edges, and equally dead when every surviving reference comes
 * from dead labels — follow the predecessor edges up to the root. a
 * value served from a dead block would dangle (its definition is
 * elided), so dead predecessors contribute neither stores nor exit
 * values to the resolution. */
aclspv_bool_t aclcur_ssa_lbl_live(aclcur_lblid_t c_lbl, h_aclspv_ctx_t h_ctx);

static aclspv_bool_t s_ssa_lbl_live(
		aclspv_id_t c_lbl,
		h_aclspv_ctx_t h_ctx,
		aclspv_wrd_t c_depth
		) {
	h_aclcur_t pl = aclcur_get_node(c_lbl, h_ctx);
	aclspv_id_t* pds = 0;
	aclspv_wrd_t c_frame = 0;
	aclspv_wrd_t np = 0;
	aclspv_wrd_t i;

	if(!pl || pl->m_class != ACLCUR_LBL)
		return 0;

	/** already proven live: monotonic, so this never goes stale. */
	if(pl->m_d.m_lbl.m_live)
		return 1;

	if(pl->m_flag0 & aclcur_flag0_lbl(ACLCUR_FLAG0_LBL_ROOT)) {
		pl->m_d.m_lbl.m_live = 1;
		return 1;
	}

	/** no incoming edges: powered off at emission. */
	unless(pl->m_num_ref)
		return 0;

	/** visited: a cycle yields nothing unless another, outer edge does.
	 * the chain is a growable scratch on the context (m_ssa_live), so the
	 * walk is not bounded by any fixed depth. */
	{
		aclspv_wrd_t* ae2f_restrict vis;
		const aclspv_wrd_t c_nvis = h_ctx->m_ssa_live.m_sz / (aclspv_wrd_t)sizeof(aclspv_id_t);

		if(h_ctx->m_ssa_live_num >= c_nvis) {
			const aclspv_wrd_t c_neo = c_nvis ? c_nvis * 2u : ACLCUR_SSA_PRED_CAP0;

			if(c_neo <= c_nvis
					|| s_aclmem_cgrow2(
						&h_ctx->m_ssa_live
						, c_neo
						, sizeof(aclspv_id_t)
						, ACLSPV_COMPILE_ALLOC_FAILED))
				return 0;
		}

		vis = (aclspv_id_t* ae2f_restrict)h_ctx->m_ssa_live.m_p;

		for(i = h_ctx->m_ssa_live_num; i --> 0; )
			if(vis[i] == c_lbl)
				return 0;

		vis[h_ctx->m_ssa_live_num++] = c_lbl;
	}

	/** alive iff at least one of its predecessors is, recursively. the
	 * walk copies the list: the recursion refills other slots, and a
	 * refill may grow (and move) the shared predecessor arena. */
	c_frame = s_ssa_pred_frame(h_ctx);
	unless(s_ssa_preds(c_lbl, &pds, &np, c_frame, h_ctx))
		return 0;

	for(i = np; i --> 0; ) {
		/** the copy may have moved under the recursion of the previous
		 * iteration: read the id back through the accessor. */
		const aclspv_id_t c_p = s_ssa_pred_copy(c_frame, h_ctx)[i];

		if(s_ssa_lbl_live(c_p, h_ctx, c_depth + 1)) {
			pl = aclcur_get_node(c_lbl, h_ctx);

			if(pl && pl->m_class == ACLCUR_LBL)
				pl->m_d.m_lbl.m_live = 1;
			return 1;
		}
	}

	return 0;
}

/** exported entry: a fresh visited chain per query. */
aclspv_bool_t aclcur_ssa_lbl_live(aclcur_lblid_t c_lbl, h_aclspv_ctx_t h_ctx) {
	const aclspv_wrd_t c_saved = h_ctx ? h_ctx->m_ssa_live_num : 0;
	aclspv_bool_t ret;

	if(!h_ctx)
		return 0;

	h_ctx->m_ssa_live_num = 0;
	ret = s_ssa_lbl_live(c_lbl, h_ctx, 0);

	/** the chain is a scratch of the query, not of the call stack: the
	 * caller keeps nothing. */
	h_ctx->m_ssa_live_num = c_saved;
	return ret;
}

/** last store that defines the whole of c_reg inside c_lbl, or 0.
 *
 * the entry walk normally reaches this block through a predecessor, and the
 * caller has already looked for the block's own last store before recursing.
 * the exception is the block a query starts at: when its cached value was
 * dropped at a label boundary and the block has no predecessors (the function
 * root), the walk would otherwise give up even though the defining store is
 * in the block's own, already-carved region. the cursor buffer is
 * append-only and a query runs while carving, so no store can follow the
 * read in that region.
 *
 * the search walks the region backwards and stops at the FIRST store that
 * writes this register's variable. only a store of the whole object (the
 * store register has the register's own type, which also covers a whole-value
 * store through an ALIAS2 view) can define it. a later component/member store
 * is narrower: the parent is then a composition, not that earlier store, so
 * the answer is 0 and the ordinary memory path keeps its authority. */
static aclspv_id_t s_ssa_block_store(
		aclspv_id_t c_reg,
		aclspv_id_t c_lbl,
		h_aclspv_ctx_t h_ctx
		) {
	h_aclcur_t p_lbl;
	h_aclcur_t p_reg;
	aclspv_id_t c_var;
	aclspv_wrd_t i;

	c_reg = aclcur_reg_resolve(c_reg, h_ctx);
	ae2f_ifezerr(c_reg)
		return 0;

	p_lbl = aclcur_get_node(c_lbl, h_ctx);
	p_reg = aclcur_get_node(c_reg, h_ctx);

	unless(p_lbl && p_reg && p_lbl->m_class == ACLCUR_LBL)
		return 0;

	/** only a Function-storage variable whose value lives entirely in SSA
	 * can be served from its own store. an address-taken register, a DEREF
	 * view, a view or an interface variable has memory as its
	 * authority: its last syntactic store may already have been overwritten
	 * through an alias the SSA walk cannot name. */
	if(!aclcur_reg_owns_storage(c_reg, h_ctx)
			|| !aclcur_reg_box_scoped(c_reg, h_ctx)
			|| aclcur_reg_needs_memory(c_reg, h_ctx))
		return 0;

	c_var = aclcur_reg_var(c_reg, h_ctx);

	for(i = p_lbl->m_d.m_lbl.m_nop; i --> 0; ) {
		h_aclcur_t p_st;
		h_aclcur_t p_st_reg;
		aclspv_bool_t c_same;

		/** re-fetch: resolving the store register may have grown the id
		 * map, and every node handle above predates this iteration. */
		p_lbl = aclcur_get_node(c_lbl, h_ctx);
		p_reg = aclcur_get_node(c_reg, h_ctx);
		ae2f_ifezerr(p_lbl && p_reg)
			return 0;

		p_st = &p_lbl[i];
		if(p_st->m_class != ACLCUR_STORE)
			continue;

		p_st_reg = aclcur_get_node(p_st->m_d.m_store.m_reg, h_ctx);
		unless(p_st_reg)
			continue;

		/** the first store to this variable is the one that matters: an
		 * exact register match, or the same variable. */
		c_same = (aclspv_bool_t)(
				p_st->m_d.m_store.m_reg == c_reg
				|| (c_var
					&& aclcur_reg_var(
						p_st->m_d.m_store.m_reg,
						h_ctx) == c_var));

		if(!c_same)
			continue;

		/** a narrower store (member/component) leaves the parent a
		 * composition; a whole-value store is a definition. */
		if(p_st_reg->m_ty != p_reg->m_ty)
			return 0;

		return p_st->m_val;
	}

	return 0;
}

/** append c_lbl to the active resolution chain, growing the context's
 * scratch buffer as needed. returns 0 when the allocation fails (the caller
 * then fails toward the memory seed). the chain is a per-query transient
 * stored on h_ctx, so it is threaded through the recursion without an
 * explicit argument and is never shrunk: it stays at its high-water mark
 * across the function. */
static aclspv_bool_t	s_ssa_visit_push(
		aclspv_id_t		c_lbl,
		h_aclspv_ctx_t		h_ctx
		) {
	x_aclspv_vec* ae2f_restrict v = &h_ctx->m_ssa_visit;
	const aclspv_wrd_t c_cap = v->m_sz / (aclspv_wrd_t)sizeof(aclspv_id_t);
	aclspv_id_t* ae2f_restrict p;

	if(h_ctx->m_ssa_visit_num >= c_cap) {
		const aclspv_wrd_t c_neo = c_cap ? c_cap * 2u : 64u;

		if(c_neo <= c_cap
				|| s_aclmem_cgrow2(
					v
					, c_neo
					, sizeof(aclspv_id_t)
					, ACLSPV_COMPILE_ALLOC_FAILED))
			return 0;
	}

	p = (aclspv_id_t* ae2f_restrict)v->m_p;
	p[h_ctx->m_ssa_visit_num++] = c_lbl;
	return 1;
}

/** value of c_reg on entry to c_lbl: a single SSA result id, or
 * ACLCUR_SSA_NONE when only a memory load can serve it.
 *
 * the active resolution chain lives on h_ctx (m_ssa_visit / m_ssa_visit_num):
 * a block reachable from itself has no value yet (the loop-header chains
 * cover the well-formed case), and recursing into it would not terminate. a
 * switch inside a loop adds such a cycle through a non-header block, which
 * the old root-only test missed. */
static aclspv_id_t	s_ssa_entry_r(
		aclspv_id_t c_reg,
		aclspv_id_t c_lbl,
		aclspv_id_t c_root,
		h_aclspv_ctx_t h_ctx,
		aclspv_wrd_t c_depth
		) {
	aclspv_id_t* pds = 0;
	aclspv_id_t v0 = 0;
	aclspv_wrd_t c_frame = 0;
	aclspv_wrd_t np = 0;
	aclspv_wrd_t nv = 0;
	aclspv_wrd_t i;

	/** a positive result already resolved for this (reg, block): reuse it
	 * instead of re-walking the predecessor chain. */
	{
		const aclspv_id_t e = s_ssa_entry_find(c_reg, c_lbl, h_ctx);

		if(e)
			return e;
	}

	{
		const aclspv_id_t* ae2f_restrict p_base
			= (const aclspv_id_t* ae2f_restrict)h_ctx->m_ssa_visit.m_p;

		for(i = h_ctx->m_ssa_visit_num; i --> 0; )
			if(p_base[i] == c_lbl)
				return ACLCUR_SSA_NONE;

		if(!s_ssa_visit_push(c_lbl, h_ctx))
			return ACLCUR_SSA_NONE;
	}

	/** recursion re-entering the block whose entry is being resolved is a
	 * loop back edge: the carried value is constant around the loop (a
	 * store inside the loop would have been found before this recursion). */
	if(c_depth && c_lbl == c_root)
		return ACLCUR_SSA_NONE;

	/** a register of an inlined body's loop scaffold never flows out of it:
	 * its value returns on the slice's OWN back edge, so carrying it here
	 * would put a definition from inside one loop on the edge of another.
	 * memory holds it and is current. */
	if(aclemit_inline_is_local(c_reg, h_ctx))
		return ACLCUR_SSA_NONE;

	/** a loop header's entry value is its authoritative chain: a read at
	 * the header created it (ACLCUR_FLAG0_PHI_AUTH), the post-carve
	 * carry fill completes the back-edge operands. serve it to any
	 * resolution that reaches the header — the body's reads over the
	 * forward edge, the carry fill on the final graph — instead of the
	 * stale pre-loop value the partially-carved graph would resolve. */
	{
		h_aclcur_t p_h = aclcur_get_node(c_lbl, h_ctx);

		if(p_h
				&& p_h->m_class == ACLCUR_LBL
				&& (p_h->m_flag0 & aclcur_flag0_lbl(ACLCUR_FLAG0_LBL_LOOP))) {
			aclspv_id_t head = s_ssa_loop_head(c_reg, c_lbl, h_ctx);

			/** a chain already serves the register. */
			if(head) {
				s_ssa_entry_note(c_reg, c_lbl, head, h_ctx);
				return head;
			}

			/** a register first read in the loop BODY (never at the
			 * header) has no chain yet: create it here, at the header.
			 * its value flows over the forward edge into the loop and
			 * the phi carries it. the create-time entry is computed
			 * exactly like s_ssa_loop_head's determinism — the store
			 * walk of the forward (earliest-carved) predecessor — so
			 * the post-carve carry fill identifies this chain by its
			 * head operand and completes the back-edge entry; the
			 * chain is marked ACLCUR_FLAG0_PHI_AUTH for that reason.
			 * a register whose forward-edge value does not resolve
			 * (globals / params / unresolved cycles) keeps the
			 * memory-seed fallthrough below. */
			{
				aclspv_id_t* f_pds = 0;
				aclspv_wrd_t f_np = 0;

				if(s_ssa_preds(c_lbl, &f_pds, &f_np, s_ssa_pred_frame(h_ctx), h_ctx)) {
					aclspv_id_t f_p0 = f_pds[0];
					aclspv_id_t f_v0 = 0;
					const aclspv_wrd_t c_saved = h_ctx->m_ssa_visit_num;
					h_aclcur_t p_st;
					aclspv_id_t id_st = aclcur_get_node_store(c_reg, f_p0, h_ctx);

					if(id_st) {
						p_st = aclcur_get_node(id_st, h_ctx);
						f_v0 = p_st ? p_st->m_val : 0;
					}
					if(!f_v0)
						f_v0 = s_ssa_entry_r(c_reg, f_p0, f_p0, h_ctx, 0);

					/** the probe answers whether the entry exists; it is
					 * not part of the caller's walk. */
					h_ctx->m_ssa_visit_num = c_saved;

					if(f_v0 && f_v0 != ACLCUR_SSA_NONE) {
						struct s_ssa_kv f_kv;

						f_kv.m_val = f_v0;
						f_kv.m_lbl = f_p0;

						head = s_ssa_chain_create(
								c_reg
								, c_lbl
								, h_ctx
								, &f_kv
								, 1
								, 1
								);
						if(head) {
							s_ssa_entry_note(c_reg, c_lbl, head, h_ctx);
							return head;
						}
					}
				}
			}
		}
	}

	/** safety net for irreducible cycles: deeper loops fail toward the
	 * memory seed instead of recursing forever. */
	if(c_depth > h_ctx->m_num_cursor + 8)
		return ACLCUR_SSA_NONE;

	/** the walk copies the list: every branch below re-enters the
	 * resolution, which refills slots and may move the shared arena. */
	c_frame = s_ssa_pred_frame(h_ctx);
	unless(s_ssa_preds(c_lbl, &pds, &np, c_frame, h_ctx)) {
		/** no predecessor can carry the entry value, but the block itself
		 * may already define it (the defining store lives in this same,
		 * already-carved region). giving up here used to force a memory
		 * seed for a value that never existed in memory. */
		v0 = s_ssa_block_store(c_reg, c_lbl, h_ctx);

		if(v0) {
			s_ssa_entry_note(c_reg, c_lbl, v0, h_ctx);
			return v0;
		}

		s_ssa_entry_note(c_reg, c_lbl, ACLCUR_SSA_NONE, h_ctx);
		return ACLCUR_SSA_NONE;
	}

	for(i = np; i --> 0; ) {
		aclspv_id_t e;
		aclspv_id_t c_p;

		/** the copy may have moved under the recursion of the previous
		 * iteration: read the id back through the accessor. */
		c_p = s_ssa_pred_copy(c_frame, h_ctx)[i];

		/** dead predecessors contribute no value: their stores and exit
		 * values are elided at emission and would dangle here. */
		unless(aclcur_ssa_lbl_live(c_p, h_ctx)) {
			continue;
		}

		e = aclcur_get_node_store(c_reg, c_p, h_ctx);

		if(e) {
			h_aclcur_t p_store = aclcur_get_node(e, h_ctx);
			e = p_store ? p_store->m_val : 0;
		}

		/** no store inside the predecessor: its entry value flows out. */
		if(!e) {
			const aclspv_wrd_t c_saved = h_ctx->m_ssa_visit_num;

			e = s_ssa_entry_r(c_reg, c_p, c_root, h_ctx, c_depth + 1);

			/** the visited set is the active chain, not a memo: each
			 * predecessor is its own branch of the walk. leaving one
			 * branch's blocks behind masks a value on the next one and
			 * can drop a live predecessor from the phi below. */
			h_ctx->m_ssa_visit_num = c_saved;
		}

		if(e == ACLCUR_SSA_NONE)
			continue;

		/** the operand list belongs to THIS frame, nested resolutions
		 * included: each one lives in its own block of the scratch, at
		 * [c_depth * m_ssa_mslot_cap, ...), so a recursion into a
		 * predecessor cannot overwrite what the caller already
		 * collected. the block is grown on demand, the stride with it
		 * (like the predecessor arena). */
		{
			aclspv_wrd_t c_cap = h_ctx->m_ssa_mslot_cap;

			if(nv >= c_cap) {
				const aclspv_wrd_t c_neo = c_cap ? c_cap * 2u : ACLCUR_SSA_PRED_CAP0;

				if(c_neo <= c_cap
						|| c_neo > (aclspv_wrd_t)0xFFFFFFFFu / 2u) {
					_aclctx_err(h_ctx, ACLSPV_COMPILE_IDX_OVERFLOW);
					s_ssa_entry_note(c_reg, c_lbl, ACLCUR_SSA_NONE, h_ctx);
					return ACLCUR_SSA_NONE;
				}

				/** growing the stride moves every frame's block: the
				 * active ones are rebuilt from their own locals, so
				 * the relocation is invisible. */
				h_ctx->m_ssa_mslot_cap = c_neo;
			}

			if((c_depth + 1u) * h_ctx->m_ssa_mslot_cap
					> h_ctx->m_ssa_mslot.m_sz / (aclspv_wrd_t)sizeof(struct s_ssa_kv)
					&& s_aclmem_cgrow2(
						&h_ctx->m_ssa_mslot
						, (c_depth + 1u) * h_ctx->m_ssa_mslot_cap
						, sizeof(struct s_ssa_kv)
						, ACLSPV_COMPILE_ALLOC_FAILED)) {
				s_ssa_entry_note(c_reg, c_lbl, ACLCUR_SSA_NONE, h_ctx);
				return ACLCUR_SSA_NONE;
			}
		}

		s_ssa_kv_at(c_depth, nv, h_ctx)->m_val = e;
		s_ssa_kv_at(c_depth, nv, h_ctx)->m_lbl = c_p;
		++nv;
	}

	if(!nv) {
		s_ssa_entry_note(c_reg, c_lbl, ACLCUR_SSA_NONE, h_ctx);
		return ACLCUR_SSA_NONE;
	}

	/** a single value converges without a phi. */
	v0 = s_ssa_kv_at(c_depth, 0, h_ctx)->m_val;
	for(i = 1; i < nv; ++i)
		if(s_ssa_kv_at(c_depth, i, h_ctx)->m_val != v0)
			break;
	if(i == nv) {
		s_ssa_entry_note(c_reg, c_lbl, v0, h_ctx);
		return v0;
	}

	/** divergent incoming values: converge at this block with a phi. */

	/** reuse the value-flow chain already built for this register at this
	 * block. one chain exists per (reg, block): a block's predecessors are
	 * complete the first time it is resolved, so its operand set is final. */
	{
		const aclspv_id_t head = s_ssa_phi_find(c_reg, c_lbl, 0, h_ctx);

		if(head) {
			s_ssa_entry_note(c_reg, c_lbl, head, h_ctx);
			return head;
		}
	}

	/** create the chain: one phi node per (value, label) operand. */
	{
		aclspv_id_t head = 0;
		aclspv_id_t prv = 0;
		h_aclcur_t p_reg = aclcur_get_node(c_reg, h_ctx);
		aclspv_id_t ty = p_reg ? p_reg->m_ty : 0;
		const aclspv_wrd_t c_nv = nv;
		const aclspv_wrd_t c_fr = c_depth;

		for(i = c_nv; i --> 0; ) {
			aclspv_id_t id_phi = aclcur_cfg_node2(0, h_ctx, 1);
			h_aclcur_t p_phi;

			ae2f_ifezerr(id_phi)
				return ACLCUR_SSA_NONE;

			/** cfg_node2 reallocates and frees the cursor buffer: re-fetch
			 * every pointer that predates the call. */
			p_phi = aclcur_get_node(id_phi, h_ctx);

			p_phi->m_class		= ACLCUR_PHI;
			p_phi->m_ty		= ty;
			p_phi->m_val		= id_phi;
			p_phi->m_lbl		= c_lbl;
			/** read the operand back through the frame accessor: the
			 * list belongs to this frame, and the arena may have moved
			 * under an earlier nested resolution. */
			p_phi->m_d.m_phi.m_lbl	= s_ssa_kv_at(c_fr, i, h_ctx)->m_lbl;
			p_phi->m_d.m_phi.m_val	= s_ssa_kv_at(c_fr, i, h_ctx)->m_val;
			p_phi->m_d.m_phi.m_nxt	= 0;
			p_phi->m_d.m_phi.m_reg	= c_reg;
			p_phi->m_flag0 = aclcur_flag0(ACLCUR_FLAG0_VALUE)
				| aclcur_flag0_phi(ACLCUR_FLAG0_PHI_SELF);

			if(prv) {
				h_aclcur_t p_prv = aclcur_get_node(prv, h_ctx);
				p_prv->m_d.m_phi.m_nxt = id_phi;
			} else {
				head = id_phi;
			}

			p_phi->m_d.m_phi.m_head = head;
			prv = id_phi;
		}

		s_ssa_phi_note(c_reg, c_lbl, head, 0, h_ctx);
		s_ssa_entry_note(c_reg, c_lbl, head, h_ctx);
		return head;
	}
}

/** fresh resolution root: one visited set per query. */
static aclspv_id_t	s_ssa_entry_i(
		aclspv_id_t c_reg,
		aclspv_id_t c_lbl,
		aclspv_id_t c_root,
		h_aclspv_ctx_t h_ctx,
		aclspv_wrd_t c_depth
		) {
	/** each root query is a new generation: NONE results memoised by an
	 * earlier query are no longer trusted, because carving between the two
	 * queries may have added the store or branch that turns NONE into a
	 * value. positive results are generation-independent. */
	(void)++h_ctx->m_ssa_qgen;
	ae2f_ifezerr(h_ctx->m_ssa_qgen)
		h_ctx->m_ssa_qgen = 1;

	/** a fresh resolution root starts a fresh visited chain, and the
	 * predecessor-copy reservations of the previous query are free again:
	 * nothing from that query is still walking a list. */
	h_ctx->m_ssa_visit_num = 0;
	h_ctx->m_ssa_preds_num = 0;

	return s_ssa_entry_r(c_reg, c_lbl, c_root, h_ctx, c_depth);
}

/** head of the loop-header authoritative chain that serves c_reg (0: none).
 *
 * the chain records the register it carries (phi.m_reg): the create-time
 * entry value is not an identity, because two registers initialized to the
 * same value in the same block present the same (value, label) pair.
 * matching on that pair served one register's chain for another as soon
 * as a nested loop resolved one header's chain through the other. */
static aclspv_id_t	s_ssa_loop_head(
		aclspv_id_t c_reg,
		aclspv_id_t c_lbl,
		h_aclspv_ctx_t h_ctx
		) {
	return s_ssa_phi_find(c_reg, c_lbl, 1, h_ctx);
}

/** create a value-flow phi chain for c_reg at c_lbl: one phi node per
 * (value, label) entry, marked ACLCUR_FLAG0_PHI_SELF (and, iff c_auth,
 * ACLCUR_FLAG0_PHI_AUTH so the post-carve carry fill completes its
 * back-edge operands). returns the chain head. */
static aclspv_id_t	s_ssa_chain_create(
		aclspv_id_t c_reg,
		aclspv_id_t c_lbl,
		h_aclspv_ctx_t h_ctx,
		const struct s_ssa_kv* ae2f_restrict r_kv,
		aclspv_wrd_t c_nv,
		aclspv_bool_t c_auth
		) {
	aclspv_id_t head = 0;
	aclspv_id_t prv = 0;
	h_aclcur_t p_reg = aclcur_get_node(c_reg, h_ctx);
	aclspv_id_t ty = p_reg ? p_reg->m_ty : 0;
	aclspv_wrd_t i;

	for(i = c_nv; i --> 0; ) {
		aclspv_id_t id_phi = aclcur_cfg_node2(0, h_ctx, 1);
		h_aclcur_t p_phi;

		ae2f_ifezerr(id_phi)
			return 0;

		/** cfg_node2 reallocates and frees the cursor buffer:
		 * re-fetch every pointer that predates the call. */
		p_phi = aclcur_get_node(id_phi, h_ctx);

		p_phi->m_class		= ACLCUR_PHI;
		p_phi->m_ty		= ty;
		p_phi->m_val		= id_phi;
		p_phi->m_lbl		= c_lbl;
		p_phi->m_d.m_phi.m_lbl	= r_kv[i].m_lbl;
		p_phi->m_d.m_phi.m_val	= r_kv[i].m_val;
		p_phi->m_d.m_phi.m_nxt	= 0;
		p_phi->m_d.m_phi.m_reg	= c_reg;
		p_phi->m_flag0 = aclcur_flag0(ACLCUR_FLAG0_VALUE)
			| aclcur_flag0_phi(ACLCUR_FLAG0_PHI_SELF)
			| (c_auth ? aclcur_flag0_phi(ACLCUR_FLAG0_PHI_AUTH) : 0);

		if(prv) {
			h_aclcur_t p_prv = aclcur_get_node(prv, h_ctx);

			p_prv->m_d.m_phi.m_nxt = id_phi;
		} else {
			head = id_phi;
		}

		p_phi->m_d.m_phi.m_head = head;
		prv = id_phi;
	}

	s_ssa_phi_note(c_reg, c_lbl, head, c_auth, h_ctx);
	return head;
}

/** the read at a loop header rides an authoritative value-flow phi
 * chain instead of memory: one node per create-time predecessor (the
 * forward edge — the back edge is not carved yet), marked
 * ACLCUR_FLAG0_PHI_AUTH, served as the chain head. reads that resolve
 * to nothing (globals / params / unresolved cycles) return 0: they
 * keep the memory seed, a seed load in the header dominates the loop. */
static aclspv_id_t	s_ssa_loop_read(
		aclspv_id_t c_reg,
		h_aclspv_ctx_t h_ctx
		) {
	h_aclcur_t p_lbl = aclcur_get_lbl_last1(h_ctx);
	aclspv_id_t* pds = 0;
	aclspv_id_t c_lbl;
	aclspv_wrd_t c_frame = 0;
	aclspv_wrd_t np = 0;
	aclspv_wrd_t nv = 0;
	aclspv_wrd_t i;

	ae2f_ifezerr(p_lbl)		return 0;
	if(!(p_lbl->m_flag0 & aclcur_flag0_lbl(ACLCUR_FLAG0_LBL_LOOP)))
		return 0;

	/** the resolutions below append cursor nodes and may realloc and free
	 * the buffer: keep the label id, never the pointer. */
	c_lbl = p_lbl->m_id;

	/** the same for the header's own read (aclemit_inline_is_local). */
	if(aclemit_inline_is_local(c_reg, h_ctx))
		return 0;

	/** a chain already serves the register: return its head. */
	{
		aclspv_id_t h = s_ssa_loop_head(c_reg, c_lbl, h_ctx);

		if(h)
			return h;
	}

	/** the loop below re-enters the resolution (s_ssa_entry_i) and then
	 * creates phis: both may move the shared predecessor arena, so the
	 * list is copied first. */
	c_frame = s_ssa_pred_frame(h_ctx);
	unless(s_ssa_preds(c_lbl, &pds, &np, c_frame, h_ctx))
		return 0;

	for(i = np; i --> 0; ) {
		h_aclcur_t p_st;
		aclspv_id_t e = 0;
		aclspv_id_t c_p;
		aclspv_id_t id_st;

		/** the copy moves under the resolution of the previous
		 * iteration: read this edge back through the accessor. */
		c_p = s_ssa_pred_copy(c_frame, h_ctx)[i];
		id_st = aclcur_get_node_store(c_reg, c_p, h_ctx);

		/** the entry value: the create-time predecessor's store, else
		 * its entry value (the existing store walk). */
		if(id_st) {
			p_st = aclcur_get_node(id_st, h_ctx);
			e = p_st ? p_st->m_val : 0;
		}
		if(!e)
			e = s_ssa_entry_i(c_reg, c_p, c_p, h_ctx, 0);

		if(!e || e == ACLCUR_SSA_NONE)
			continue;

		{
			aclspv_wrd_t c_cap = h_ctx->m_ssa_mslot_cap;

			if(nv >= c_cap) {
				const aclspv_wrd_t c_neo = c_cap ? c_cap * 2u : ACLCUR_SSA_PRED_CAP0;

				if(c_neo <= c_cap
						|| c_neo > (aclspv_wrd_t)0xFFFFFFFFu / 2u) {
					_aclctx_err(h_ctx, ACLSPV_COMPILE_IDX_OVERFLOW);
					return 0;
				}
				h_ctx->m_ssa_mslot_cap = c_neo;
			}

			if(h_ctx->m_ssa_mslot_cap
					> h_ctx->m_ssa_mslot.m_sz / (aclspv_wrd_t)sizeof(struct s_ssa_kv)
					&& s_aclmem_cgrow2(
						&h_ctx->m_ssa_mslot
						, h_ctx->m_ssa_mslot_cap
						, sizeof(struct s_ssa_kv)
						, ACLSPV_COMPILE_ALLOC_FAILED))
				return 0;
		}

		s_ssa_kv_at(0, nv, h_ctx)->m_val = e;
		s_ssa_kv_at(0, nv, h_ctx)->m_lbl = c_p;
		++nv;
	}

	/** the read does not resolve: the memory seed serves it. */
	if(!nv)
		return 0;

	/** create the authoritative chain: one phi node per entry. */
	return s_ssa_chain_create(
			c_reg
			, c_lbl
			, h_ctx
			, s_ssa_kv_at(0, 0, h_ctx)
			, nv
			, 1
			);
}

/** value of c_reg on entry of the current block, or ACLCUR_SSA_NONE. */
static aclspv_id_t	s_ssa_entry(
		aclspv_id_t c_reg,
		h_aclspv_ctx_t h_ctx
		) {
	h_aclcur_t p_lbl = aclcur_get_lbl_last1(h_ctx);

	ae2f_ifezerr(p_lbl)
		return ACLCUR_SSA_NONE;

	return s_ssa_entry_i(c_reg, p_lbl->m_id, p_lbl->m_id, h_ctx, 0);
}

static aclspv_id_t	s_load_without_phi(
		aclspv_id_t c_reg,
		h_aclspv_ctx_t h_ctx,
		acltrl_t* ae2f_restrict r_lit_opt,
		h_aclcur_t* ae2f_restrict	r_new_load,
		const aclspv_bool_t c_explicit
		) {
	h_aclcur_t p = aclcur_get_node(c_reg, h_ctx);
	ae2f_ifezerr(p) return 0;
	ae2fpat_assertassume_strict(p->m_class == ACLCUR_REG);

	/** a function parameter is an SSA value: its value id is the value, and
	 * it stays valid across labels. no LOAD node, no OpLoad.
	 *
	 * the KIND lives on the object, which a view shares — so the test also
	 * insists this register is not a view of it. a view projects a REGION of
	 * the parameter, and its own value is what a load must resolve. */
	if(!aclcur_reg_is_view(c_reg, h_ctx)
			&& aclcur_reg_box_kind(c_reg, h_ctx) == (aclspv_wrd_t)ACLCUR_BOX_KIND_PARAM) {
		/** a parameter holds a value in SSA; it is read through its tracker
		 * like any other register, so the register carries no cache of its own.
		 * the initial bind (aclcur_cfg_reg1 / inline) records it there. */
		if(r_lit_opt && (aclcur_reg_memo_mask(c_reg, h_ctx) & ACLTRL_MASK_LTRL))
			*r_lit_opt = aclcur_reg_memo_lit(c_reg, h_ctx);

		return aclcur_reg_memo_val(c_reg, h_ctx);
	}

	/** an interface variable whose value IS its own address (an entry point's
	 * argument, an OpenCL builtin): reading it yields the OpVariable id itself
	 * — no LOAD node and no OpCopyObject. the variable already has the
	 * register's pointer type, so the id is a valid pointer value operand.
	 *
	 * three shapes still need the load instruction: a WRAPPED argument (its
	 * variable is a struct, so an access chain gets the member-0 pointer), an
	 * OPAQUE resource (the handle lives behind the variable), and an UNTYPED
	 * pointer (the copy carries the data type). */
	if(!c_explicit
			&& !aclcur_reg_is_view(c_reg, h_ctx)
			&& aclcur_reg_box_addr_value(c_reg, h_ctx)
			&& !p->m_d.m_reg.m_id_native
			&& !aclty_is_opaque_resource(p->m_ty, h_ctx)) {
		const aclty_t* ae2f_restrict p_ty = aclty_find(p->m_ty, h_ctx);

		if(!(p_ty && p_ty->m_class == ACLTY_UNTYPED_PTR)) {
			const aclspv_id_t c_addr = aclcur_reg_box_addr(c_reg, h_ctx);

			if(c_addr)
				return c_addr;
		}
	}

	if(aclcur_reg_memo_tracked(c_reg, h_ctx) && !c_explicit) {
		/** the cached value carries the write generations it was taken at: a
		 * store to the same var — or any write through a pointer this
		 * compiler cannot name — makes it stale without touching this node. */
		if(aclcur_reg_val_current(c_reg, h_ctx)) {
			if(r_lit_opt && (aclcur_reg_memo_mask(c_reg, h_ctx) & ACLTRL_MASK_LTRL))
				*r_lit_opt = aclcur_reg_memo_lit(c_reg, h_ctx);

			return aclcur_reg_memo_val(c_reg, h_ctx);
		}

		/** stale: drop it, and take the memory path where memory is the
		 * authority for this register (a plain SSA local keeps the flow's
		 * value: re-resolving it from memory would load storage that need
		 * not exist). */
		aclcur_reg_memo_untrack(c_reg, h_ctx);

		if(aclcur_reg_needs_memory(c_reg, h_ctx))
			goto LBL_MEM;
	}

	/** an alias write is one whose var this compiler could not name (a
	 * pointer parameter, a call, a pointer read back from memory): it may
	 * have landed here, and the SSA value flow predates it, so the read must
	 * come from memory. an SSA-only register (needs no memory) keeps the SSA
	 * resolution. */
	{
		const aclspv_bool_t c_stale = (aclspv_bool_t)(
				aclcur_reg_memo_alias(c_reg, h_ctx) != h_ctx->m_gen_alias
				&& aclcur_reg_needs_memory(c_reg, h_ctx));

		if(c_stale)
			goto LBL_MEM;
	}

	/** 
	 * loading is required to be marked in this stage.
	 * that means in here, p->m_val SHOULD BE zero.
	 * */
	ae2f_ifnezerr(aclcur_reg_memo_val(c_reg, h_ctx)) return 0;

	/** non-explicit: the register's value is a property of the control
	 * flow, not of its storage. resolve the value entering the current
	 * block: a single value serves directly, a divergent join converges
	 * in a phi, and only the interface seeds (params / globals, first
	 * touched by a load) keep the ordinary OpLoad.
	 *
	 * the loop header's reads ride an authoritative phi chain instead:
	 * the value enters the loop once (over the forward edge), then the
	 * phi carries it — the post-carve fill appends the back-edge
	 * operands, so the loop emits no OpLoad/OpStore of its carried
	 * registers. reads that resolve to nothing keep the memory seed: a
	 * seed load in the header dominates the whole loop. */
	unless(c_explicit) {
		h_aclcur_t p_lbl = aclcur_get_lbl_last1(h_ctx);
		aclspv_id_t id_ssa = 0;

		if(p_lbl && (p_lbl->m_flag0 & aclcur_flag0_lbl(ACLCUR_FLAG0_LBL_LOOP)))
			id_ssa = s_ssa_loop_read(c_reg, h_ctx);
		else
			id_ssa = s_ssa_entry(c_reg, h_ctx);

		if(id_ssa && id_ssa != ACLCUR_SSA_NONE) {
			h_aclcur_t p_b;

			/** the resolution may have grown the cursor buffer:
			 * re-fetch the register before touching it. */
			p = aclcur_get_node(c_reg, h_ctx);
			p_b = aclcur_get_node(id_ssa, h_ctx);

			{
				acltrl_t L = {0, };

				aclcur_reg_memo_track(c_reg, id_ssa, L, 0, h_ctx);
			}

			aclcur_reg_val_mark(c_reg, h_ctx);

			if(r_lit_opt && p_b
					&& (aclcur_get_load_lit(id_ssa, h_ctx).m_mask
						& ACLTRL_MASK_LTRL))
				*r_lit_opt = aclcur_get_load_lit(id_ssa, h_ctx).m_lit;

			return id_ssa;
		}

		/** no graph value: the memory seed load below serves it.
		 *
		 * ACLSPV_CTX_FLAG0_ERROR_UNASSIGNED_VAL_USED makes that an explicit
		 * rejection instead. With the flag off the seed load proceeds, and
		 * s_load_reg tracks its result for the rest of the branch, so the
		 * value is evaluated once and reused rather than reloaded.
		 *
		 * two exclusions, both load-bearing rather than cosmetic:
		 *
		 * - STORAGE CLASS. A seeded parameter or interface variable reaches
		 *   this fall-through legitimately: its value IS this seed load, and
		 *   nothing else distinguishes it here — the TRACKED flag, m_val and
		 *   the resolver's answer are bit-identical to an unassigned local's.
		 *   args.c cannot produce a Function-storage parameter at all (it
		 *   reaches default: -> ACLSPV_DIAG_CODE_STORAGE_CLASS_UNDEFINED),
		 *   while vardecl always passes Function, so this closes the class
		 *   rather than the individual cases. That invariant is
		 *   undocumented and load-bearing; keep it.
		 *
		 * - ARRAYS. Reading an array value is an artifact of the visit
		 *   cascade: simple.h value-loads the array register, and the
		 *   subscript carve then discards that value and re-derives the
		 *   register from the cursor. The array's real value is its own
		 *   address. Until that cascade stops loading it, an array must not
		 *   be reported unassigned.
		 *
		 * note what this is NOT: a definite-assignment analysis. A register
		 * assigned on one arm and not another still resolves to its single
		 * stored value and is accepted. */
		{
			const aclty_t* ae2f_restrict P_TY;
			aclspv_id_t		c_var;
			h_aclcur_t		P_VAR;
			CXCursor		VAR;
			aclspv_diag_edit_seed_t EDIT;

			/** the failed resolution above may have grown the cursor
			 * buffer: the register pointer fetched at entry is stale. */
			p = aclcur_get_node(c_reg, h_ctx);
			ae2f_ifezerr(p) return 0;

			P_TY = aclty_find(p->m_ty, h_ctx);

			if(	(h_ctx->m_usrcfg.m_flag0
						& ACLSPV_CTX_FLAG0_ERROR_UNASSIGNED_VAL_USED)
				&&	p->m_d.m_reg.m_storage_class == SpvStorageClassFunction
				&&	!(P_TY && P_TY->m_class == ACLTY_ARR)
				&&	!s_reg_ever_stored(c_reg, h_ctx)
				) {
				const char MSG[] =
					"[aclcur::load] a variable is read before it "
					"is assigned, and no value reaches this branch";

				/** a view, a pure alias and a DEREF view all name their
				 * storage through a root variable register. use that root's
				 * declaration cursor, not the cursors of the view or the
				 * read expression. */
				c_var = aclcur_reg_var(
						aclcur_reg_resolve(c_reg, h_ctx), h_ctx);
				P_VAR = c_var ? aclcur_get_node(c_var, h_ctx) : 0;
				VAR = P_VAR ? P_VAR->m_cur : clang_getNullCursor();

				if(!clang_Cursor_isNull(VAR)
						&& VAR.kind == CXCursor_VarDecl
						&& clang_Cursor_isNull(
							clang_Cursor_getVarDeclInitializer(VAR))
						&& !acldiag_edit_insert_cursor_end(VAR
							, " = {0}", 6, &EDIT)) {
					(void)acldiag_reject_cursor_fix(h_ctx, VAR
							, ACLSPV_DIAG_CODE_UNASSIGNED_VALUE
							, MSG, (aclspv_wrd_t)(sizeof(MSG) - 1u)
							, ACLSPV_DIAG_FIX_INITIALIZE_VALUE
							, &EDIT, 1);
				} else if(!clang_Cursor_isNull(VAR)) {
					acldiag_reject_cursor(h_ctx, VAR
							, ACLSPV_DIAG_CODE_UNASSIGNED_VALUE
							, MSG, (aclspv_wrd_t)(sizeof(MSG) - 1u));
				} else {
					p = aclcur_get_node(c_reg, h_ctx);
					if(p && !clang_Cursor_isNull(p->m_cur))
						acldiag_reject_cursor_point(h_ctx
								, p->m_cur
								, ACLSPV_DIAG_CODE_UNASSIGNED_VALUE
								, MSG, (aclspv_wrd_t)(sizeof(MSG) - 1u));
					else
						acldiag_reject(h_ctx
								, ACLSPV_DIAG_CODE_UNASSIGNED_VALUE
								, MSG, (aclspv_wrd_t)(sizeof(MSG) - 1u));
				}

				return 0;
			}
		}
	}

LBL_MEM:
	{
		const aclspv_id_t c_addr = aclcur_reg_addr(c_reg, h_ctx);
		aclspv_id_t load;
		h_aclcur_t p_load;
		h_aclcur_t p_lbl;

		if(c_addr && c_addr != c_reg) {
			h_aclcur_t p_addr = aclcur_get_node(c_addr, h_ctx);
			if(p_addr) (void)++p_addr->m_num_ref;
		}

		load	= aclcur_cfg_node(0, h_ctx);
		p_load	= aclcur_get_node(load, h_ctx);
		p_lbl	= aclcur_get_lbl_last1(h_ctx);

		p = aclcur_get_node(c_reg, h_ctx);

		ae2f_ifezerr(p_load)				return 0;
		ae2f_ifezerr(p)					return 0;
		ae2f_ifezerr(p_lbl)				return 0;

		p_load->m_class			= ACLCUR_LOAD;
		p_load->m_ty			= p->m_ty;
		p_load->m_num_ref		= 0;
		p_load->m_d.m_load.m_reg	= c_reg;
		p_load->m_d.m_load.m_addr	= c_addr;
		p_load->m_lbl			= p_lbl->m_id;
		p_load->m_flag0 |= aclcur_flag0(ACLCUR_FLAG0_VALUE);
		if(c_explicit)
			p_load->m_flag0 |= aclcur_flag0_load(ACLCUR_FLAG0_LOAD_EXPLICIT);
		p_load->m_val			= p_load->m_id;

		(void)++p->m_num_ref;

		*r_new_load = p_load;
		return p_load->m_id;
	}

	ae2f_unreachable();
}

#include "./lbl/dfs.h"
#include "./store.h"
#include "./phi.h"

typedef struct {
	h_aclspv_ctx_t	m_ctx;
	aclspv_id_t	m_lbl;
	aclspv_id_t	m_reg;
	aclspv_id_t	m_load;
} s_load_phi_t;

static enum ACLCUR_LBL_DFS_ s_load_phi(
		h_aclcur_t		h_child,
		ae2f_unused h_aclcur_t	h_par_opt,
		void* ae2f_restrict	rdwr_client
		) {
	const s_load_phi_t* ae2f_restrict p = rdwr_client;
	aclspv_id_t	store;

	if(h_child->m_lbl == p->m_lbl)
		return ACLCUR_LBL_DFS_IN;

	unless(aclcur_lbl_is_reachable_uc(
				h_child->m_lbl
				, p->m_lbl
				, p->m_ctx))
		return ACLCUR_LBL_DFS_IN;

	unless((store = aclcur_get_node_store(
					p->m_reg
					, h_child->m_lbl
					, p->m_ctx
					))) return ACLCUR_LBL_DFS_IN;

	aclcur_cfg_load_phi(
			p->m_load
			, h_child->m_lbl
			, p->m_ctx);

	return ACLCUR_LBL_DFS_IN;
}

static aclspv_id_t	s_load_reg(
		aclspv_id_t c_reg,
		h_aclspv_ctx_t h_ctx,
		acltrl_t* ae2f_restrict r_lit_opt,
		const aclspv_bool_t c_explicit
		) {
	h_aclcur_t	p_load = 0;
	h_aclcur_t	p_lbl;
	aclspv_id_t id_val;
	aclspv_id_t c_ref;
	s_load_phi_t phi;

	/** the caller may have passed an alias: it is referenced, too. */
	c_ref	= c_reg;

	/** alias register has no storage: load what it really is. */
	c_reg = aclcur_reg_resolve(c_reg, h_ctx);
	ae2f_ifezerr(c_reg)	return 0;

	/** 
	 * value for current branch 
	 * */
	id_val = s_load_without_phi(
			c_reg
			, h_ctx
			, r_lit_opt
			, &p_load
			, c_explicit
			);

	/** loading is not required. */
	ae2f_ifezerr(p_load)
		return id_val;

	/** the alias the load went through is a reference on it, too. */
	if(c_ref != c_reg)
		(void)++aclcur_get_node(c_ref, h_ctx)->m_num_ref;

	p_load->m_flag0 |= aclcur_flag0(ACLCUR_FLAG0_VALUE);


	ae2f_ifezerr(p_lbl = aclcur_get_node(
				p_load->m_lbl
				, h_ctx
				)) return 0;

	phi.m_lbl	= p_load->m_lbl;
	phi.m_reg	= c_reg;
	phi.m_ctx	= h_ctx;
	phi.m_load	= p_load->m_id;

	/** 
	 * register phi by label.
	 * provided phi was actually required, turn ACLCUR_FLAG0_OFF_REG_CHANGED on
	 * */
	aclcur_lbl_dfs(
			p_lbl->m_d.m_lbl.m_root
			, s_load_phi
			, &phi
			, h_ctx
		      );

	/** after load, value is tracked. the memo lives on the register's
	 * tracker, not on the register: this used to stamp the register's own
	 * TRACKED flag and m_val directly, which after the memo migration left
	 * the tracker empty — every later read of a seeded register missed the
	 * memo and re-resolved instead of reusing (a fresh seed node per read,
	 * which in turn broke the holder dedup on the pointer value). */
	{
		acltrl_t L = {0, };

		aclcur_reg_memo_track(c_reg, id_val, L, 0, h_ctx);
	}

	aclcur_reg_val_mark(c_reg, h_ctx);

	return id_val;
}

aclspv_vid_t	aclcur_load_reg(
		aclcur_regid_t c_reg,
		h_aclspv_ctx_t h_ctx,
		acltrl_t* ae2f_restrict r_lit_opt
		) {
	return s_load_reg(c_reg, h_ctx, r_lit_opt, 0);
}

aclspv_vid_t	aclcur_load_reg_explicit(
		aclcur_regid_t c_reg,
		h_aclspv_ctx_t h_ctx,
		acltrl_t* ae2f_restrict r_lit_opt
		) {
	return s_load_reg(c_reg, h_ctx, r_lit_opt, 1);
}

/** number of authoritative loop chains currently in the graph. */
static aclspv_wrd_t	s_ssa_auth_count(h_aclspv_ctx_t h_ctx) {
	aclspv_wrd_t n = 0;
	aclspv_wrd_t i;

	for(i = h_ctx->m_num_cursor; i --> 0; ) {
		h_aclcur_t q = &s_get_buf(h_ctx)[i];

		if(q->m_class == ACLCUR_PHI
				&& (q->m_flag0 & aclcur_flag0_phi(ACLCUR_FLAG0_PHI_AUTH)))
			++n;
	}

	return n;
}

/** post-carve, pre-emit: complete the loop-header authoritative phi
 * chains (ACLCUR_FLAG0_PHI_AUTH) with the final-graph carries.
 *
 * the back edge is carved after the header's reads resolve, so each
 * chain carries only its forward-edge entry; this walks the final
 * immediate predecessors of every live loop header and appends the
 * missing edge entries, one per predecessor:
 *   carry(P)  = value of the chain's register on entry of P (on the
 *               final graph), else
 *               the header's last store of the register (its block-exit
 *               value), else
 *               the chain head itself (self-referential: the header
 *               dominates the back-edge predecessor).
 * the chain then holds exactly the header's final predecessors: the
 * OpPhi emitted by the block hoist is complete and val-valid. */
static aclspv_compile_t	s_ssa_fill_pass(h_aclspv_ctx_t h_ctx) {
	aclspv_wrd_t i, j;

	for(i = h_ctx->m_num_cursor; i --> 0; ) {
		h_aclcur_t q = &s_get_buf(h_ctx)[i];
		aclspv_id_t lbl;

		if(q->m_class != ACLCUR_LBL
				|| !(q->m_flag0 & aclcur_flag0_lbl(ACLCUR_FLAG0_LBL_LOOP))
				|| !aclcur_ssa_lbl_live(q->m_id, h_ctx))
			continue;

		/** cfg_node2 appends below may realloc and free the cursor
		 * buffer: the label id is captured once and substituted for
		 * every later q deref. */
		lbl = q->m_id;

		for(j = 0; j < h_ctx->m_num_cursor; ++j) {
			h_aclcur_t qp = &s_get_buf(h_ctx)[j];
			aclspv_id_t head;
			aclspv_id_t reg = 0;
			aclspv_id_t* pds = 0;
			aclspv_wrd_t c_frame = s_ssa_pred_frame(h_ctx);
			aclspv_wrd_t npd = 0;
			aclspv_wrd_t ncov = 0;
			aclspv_wrd_t k, m;

			if(qp->m_class != ACLCUR_PHI
					|| !(qp->m_flag0 & aclcur_flag0_phi(ACLCUR_FLAG0_PHI_AUTH))
					|| qp->m_lbl != lbl)
				continue;

			head = aclcur_phi_head(qp->m_id, h_ctx);
			ae2f_ifezerr(head)
				continue;

			/** the chain's register: recorded when the chain was created. */
			reg = qp->m_d.m_phi.m_reg;
			if(!reg)
				continue;

			/** the labels the chain already covers, collected into the
			 * growable scratch h_ctx->m_ssa_cov: the chain, like the
			 * predecessor list, has no compile-time length. m_sz is kept
			 * as the used bytes. */
			h_ctx->m_ssa_cov.m_sz = 0;
			{
				aclspv_id_t idc = head;

				while(idc) {
					h_aclcur_t qc;
					aclspv_id_t* ae2f_restrict cov;
					const aclspv_wrd_t c_used =
						h_ctx->m_ssa_cov.m_sz / (aclspv_wrd_t)sizeof(aclspv_id_t);

					if((c_used + 1u) * (aclspv_wrd_t)sizeof(aclspv_id_t) > h_ctx->m_ssa_cov.m_sz_real) {
						const aclspv_wrd_t c_cap =
							h_ctx->m_ssa_cov.m_sz_real / (aclspv_wrd_t)sizeof(aclspv_id_t);
						const aclspv_wrd_t c_neo = c_cap ? c_cap * 2u : ACLCUR_SSA_PRED_CAP0;

						if(c_neo <= c_cap
								|| s_aclmem_cgrow2(
									&h_ctx->m_ssa_cov
									, c_neo
									, sizeof(aclspv_id_t)
									, ACLSPV_COMPILE_ALLOC_FAILED))
							return ACLSPV_COMPILE_ALLOC_FAILED;
					}

					qc = aclcur_get_node(idc, h_ctx);
					if(!qc)
						break;

					cov = (aclspv_id_t* ae2f_restrict)h_ctx->m_ssa_cov.m_p;
					cov[c_used] = qc->m_d.m_phi.m_lbl;
					h_ctx->m_ssa_cov.m_sz = (c_used + 1u) * (aclspv_wrd_t)sizeof(aclspv_id_t);
					++ncov;
					idc = qc->m_d.m_phi.m_nxt;
				}
			}

			/** the carries below re-enter the resolution, which may
			 * move the predecessor arena: iterate a copy. */
			unless(s_ssa_preds(lbl, &pds, &npd, c_frame, h_ctx))
				continue;

			for(k = 0; k < npd; ++k) {
				aclspv_id_t carry = 0;
				aclspv_id_t c_p;
				aclspv_bool_t covered = 0;
				const aclspv_id_t* ae2f_restrict cov =
					(const aclspv_id_t* ae2f_restrict)h_ctx->m_ssa_cov.m_p;

				/** the copy moves under the carries of the previous
				 * edge: read this one back through the accessor. */
				c_p = s_ssa_pred_copy(c_frame, h_ctx)[k];

				for(m = 0; m < ncov; ++m)
					if(cov && cov[m] == c_p) {
						covered = 1;
						break;
					}
				if(covered)
					continue;

				/** the value the predecessor leaves on the back edge, on the
				 * final graph.
				 *
				 * a loop index incremented in the continue block (`i = i + 1`)
				 * is stored THERE, so its block-exit value is that store, not
				 * its entry. the store is checked FIRST: a register written in
				 * the predecessor leaves exactly that value, whereas its entry
				 * would be the pre-increment (pre-loop) value flowing in from
				 * the header — the very chain this fill is completing. */
				{
					h_aclcur_t p_st;
					aclspv_id_t id_st = aclcur_get_node_store(reg, c_p, h_ctx);

					carry = 0;
					if(id_st) {
						p_st = aclcur_get_node(id_st, h_ctx);
						carry = p_st ? p_st->m_val : 0;
					}
				}

				/** no store in the predecessor: its entry value flows out. */
				if(!carry || carry == ACLCUR_SSA_NONE)
					carry = s_ssa_entry_i(reg, c_p, c_p, h_ctx, 0);

				/** still nothing: the chain head itself.
				 *
				 * the head lives in the header block, so naming it is only
				 * sound for an operand of a HEADER edge. on a BACK edge it
				 * is a forward reference — the phi would name a value
				 * defined after it. a back edge that resolves to nothing
				 * therefore drops the register back to memory (which the
				 * back-edge store keeps current) instead of inventing an
				 * operand. */
				if(!carry || carry == ACLCUR_SSA_NONE) {
					if(c_p != lbl
							&& aclemit_inline_is_local(reg, h_ctx)
							&& !aclcur_get_node_store(reg, c_p, h_ctx))
						continue;

					carry = head;
				}

				/** append {carry, pred} at the chain tail. */
				{
					aclspv_id_t tail = head;
					aclspv_id_t id_phi;
					h_aclcur_t p_tail;
					h_aclcur_t p_phi;

					while(tail) {
						h_aclcur_t q_t = aclcur_get_node(tail, h_ctx);

						if(!q_t || !q_t->m_d.m_phi.m_nxt)
							break;
						tail = q_t->m_d.m_phi.m_nxt;
					}

					id_phi = aclcur_cfg_node2(0, h_ctx, 1);
					ae2f_ifezerr(id_phi)
						return ACLSPV_COMPILE_ALLOC_FAILED;

					/** cfg_node2 may have reallocated the buffer:
					 * re-fetch the chain pointers. */
					p_phi	= aclcur_get_node(id_phi, h_ctx);
					p_tail	= aclcur_get_node(tail, h_ctx);

					p_phi->m_class		= ACLCUR_PHI;
					p_phi->m_ty		= p_tail ? p_tail->m_ty : 0;
					p_phi->m_val		= id_phi;
					p_phi->m_lbl		= lbl;
					p_phi->m_d.m_phi.m_lbl	= c_p;
					p_phi->m_d.m_phi.m_val	= carry;
					p_phi->m_d.m_phi.m_nxt	= 0;
					p_phi->m_d.m_phi.m_reg	= reg;
					p_phi->m_d.m_phi.m_head	= head;
					p_phi->m_flag0 = aclcur_flag0(ACLCUR_FLAG0_VALUE)
						| aclcur_flag0_phi(ACLCUR_FLAG0_PHI_SELF)
						| aclcur_flag0_phi(ACLCUR_FLAG0_PHI_AUTH);

					if(p_tail)
						p_tail->m_d.m_phi.m_nxt = id_phi;
				}
			}
		}
	}

	return ACLSPV_COMPILE_OK;
}

/** post-carve entry: run fill passes until no new authoritative chain can
 * appear.
 *
 * resolving a carry can create a chain that did not exist at carve time
 * (a header that only reads the register through a nested loop). such a
 * chain lands after its own header's pass, so a single sweep can leave it
 * one-operand-short. every pass completes every chain it visits, and one
 * (register, header) pair owns at most one chain, so the sweep converges. */
aclspv_compile_t aclcur_ssa_loop_carry_fill(h_aclspv_ctx_t h_ctx) {
	aclspv_wrd_t pass;

	for(pass = 0; pass < 256; ++pass) {
		const aclspv_wrd_t c_before = s_ssa_auth_count(h_ctx);
		aclspv_compile_t ret = s_ssa_fill_pass(h_ctx);

		ae2f_ifnezerr(ret)
			return ret;

		if(s_ssa_auth_count(h_ctx) == c_before)
			break;
	}

	return ACLSPV_COMPILE_OK;
}
