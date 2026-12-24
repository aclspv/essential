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

#include "./op.h"
#include <aclctx/err.h>
#include "./load/get.h"
#include "./util.h"

#include <ae2f/cc/pause.h>

#include <aclconst/specop.h>
#include <aclutil/emitx.h>

/** the one-operand instruction body: `c_dedup` says whether an equal
 * instruction earlier in the block may be reused. */
static aclspv_id_t s_cfg_op1(
		aclspv_id_reserved_t	c_newid_opt,
		enum SpvOp_	c_op,
		aclty_id_t	c_ty,
		aclcur_vid_t	c_o0,
		const aclspv_bool_t	c_dedup,
		h_aclspv_ctx_t	h_ctx
		) {
	aclcur_t op0 = aclcur_get_load(c_o0, h_ctx);
	h_aclcur_t p_o0;
	ae2f_ifezerr(op0.m_val) return 0;

	/** constant operands are permitted: their ids are emitted as raw operands. */
	p_o0 = op0.m_id ? aclcur_get_node(op0.m_id, h_ctx) : 0;

#if	__ACLSPV_CHECK_EXTRA
	ae2f_ifnezerr(op0.m_id && !p_o0) {
		err_puts(
				"operand node missing on aclcur op1.\n"
				"it should be handled on aclemit.\n"
				);
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 0;
	}
#else
	ae2f_assume_strict(!op0.m_id || p_o0);
#endif

	if(c_dedup) {
		/** only nodes of the currently open block are eligible: an earlier
		 * node in the same block always dominates the new one, while a node
		 * from another block may only reach the merge through a sibling arm. */
		const aclspv_id_t id_hit = aclcur_opdedup_find(
				ACLCUR_OP1, c_op, c_ty, c_o0, 0, 0, h_ctx);

		if(id_hit)
			return id_hit;
	}

	/** need new */
	{
		aclspv_id_t op1 = aclcur_cfg_node(c_newid_opt, h_ctx);
		h_aclcur_t p_op1 = aclcur_get_node(op1, h_ctx);

		/** cfg_node regrows (reallocs) the cursor buffer: re-resolve the operand. */
		p_o0 = op0.m_id ? aclcur_get_node(op0.m_id, h_ctx) : 0;

		p_op1->m_class = ACLCUR_OP1;
		p_op1->m_val = p_op1->m_id;
		p_op1->m_flag0 = aclcur_flag0(ACLCUR_FLAG0_VALUE);
		p_op1->m_ty = c_ty;
		p_op1->m_d.m_op.m_op = c_op;
		p_op1->m_d.m_op.m_o[0] = c_o0;

		if(p_o0)	(void)++p_o0->m_num_ref;

		(void)aclcur_opdedup_add(ACLCUR_OP1, c_op, c_ty, c_o0, 0, 0, op1, h_ctx);

		return p_op1->m_id;
	}

	ae2f_unreachable();
}

aclspv_id_t aclcur_cfg_op1(
		aclspv_id_reserved_t	c_newid_opt,
		enum SpvOp_	c_op,
		aclty_id_t	c_ty,
		aclcur_vid_t	c_o0,
		h_aclspv_ctx_t	h_ctx
		) {
	return s_cfg_op1(c_newid_opt, c_op, c_ty, c_o0, 1, h_ctx);
}

aclspv_id_t aclcur_cfg_op1n(
		aclspv_id_reserved_t	c_newid_opt,
		enum SpvOp_	c_op,
		aclty_id_t	c_ty,
		aclcur_vid_t	c_o0,
		h_aclspv_ctx_t	h_ctx
		) {
	return s_cfg_op1(c_newid_opt, c_op, c_ty, c_o0, 0, h_ctx);
}

/* ── per-block instruction dedup scratch ─────────────────────────────────── */

/* ================================================================== */
/* dominance of a record's block over the currently open block.         */
/*                                                                      */
/* derived from the TARGETING-BRANCH chain, not a push/pop LIFO: at      */
/* carve time the branch that names a block has already been carved (it  */
/* is what named it), so every block but the root has exactly one such   */
/* branch and walking that chain up enumerates its ancestry. no          */
/* bookkeeping is needed at the ~15 label-open sites.                     */
/* ================================================================== */

/** the block id of the first branch (in cursor order) that TARGETS c_lbl,
 * i.e. the branch that named it. 0 when c_lbl is the root / unreferenced.
 *
 * NOTE the trap: a label node's `m_lbl` is its OWN id (aclcur_cfg_lbl ends
 * with `return p->m_lbl = p->m_id`), NOT its lexical parent, so the parent
 * cannot be read off the node. it has to be found by scanning for a branch
 * whose target set contains c_lbl. */
static aclspv_id_t s_lbl_parent(aclspv_id_t c_lbl, h_aclspv_ctx_t h_ctx) {
	const aclcur_t* ae2f_restrict p_buf = s_get_buf(h_ctx);
	const h_aclcur_t p_own = aclcur_get_node(c_lbl, h_ctx);
	aclspv_wrd_t i;
	aclspv_wrd_t own = ACLCUR_IDX_INVAL;

	/** THE STAMPED ANSWER FIRST. aclcur_cfg_lbl recorded this block's parent
	 * when it opened the block, from a scan it was already doing for the edge
	 * count. recomputing it here — one full buffer scan per query — is what
	 * made a long body quadratic (89% of a 5000-statement build). */
	if(p_own && p_own->m_class == ACLCUR_LBL
			&& p_own->m_d.m_lbl.m_parent_ready)
		return p_own->m_d.m_lbl.m_parent;

	if(!c_lbl)
		return 0;

	for(i = 0; i < h_ctx->m_num_cursor; ++i) {
		const aclcur_t* q = &p_buf[i];
		aclspv_bool_t hit = 0;

		if(q->m_class == ACLCUR_LBL) {
			if(q->m_id == c_lbl)
				own = i;
			continue;
		}

		switch(q->m_class) {
			case ACLCUR_J:
				hit = (q->m_d.m_j.m_lbl == c_lbl);
				break;

			case ACLCUR_JC:
				hit = (q->m_d.m_jc.m_lbl_true == c_lbl
						|| q->m_d.m_jc.m_lbl_false == c_lbl
						|| q->m_d.m_jc.m_merge == c_lbl
						|| q->m_d.m_jc.m_continue == c_lbl);
				break;

			default:
				break;
		}

		/** the branch that NAMES a block precedes it. a branch after the
		 * block is a back edge (a loop) and does not make it the parent. */
		if(!hit || (own != ACLCUR_IDX_INVAL && i > own))
			continue;

		{
			aclspv_wrd_t j = i;

			while(j-- > 0) {
				if(p_buf[j].m_class == ACLCUR_LBL)
					return p_buf[j].m_id;
			}
		}

		return 0;
	}

	return 0;
}

/** the depth of c_lbl along its targeting-branch chain: 0 for the root,
 * 1 + (the depth of the block that branches to it) otherwise. */
static aclspv_wrd_t s_lbl_depth(aclspv_id_t c_lbl, h_aclspv_ctx_t h_ctx) {
	aclspv_wrd_t n = h_ctx ? h_ctx->m_num_cursor : 0;
	aclspv_wrd_t d = 0;
	h_aclcur_t p_own = aclcur_get_node(c_lbl, h_ctx);

	/** the stamped depth, when there is one: it was fixed at block open. */
	if(p_own && p_own->m_class == ACLCUR_LBL
			&& p_own->m_d.m_lbl.m_parent_ready)
		return p_own->m_d.m_lbl.m_depth;

	while(c_lbl && n--) {
		const aclspv_id_t c_par = s_lbl_parent(c_lbl, h_ctx);

		if(!c_par || c_par == c_lbl)
			break;

		c_lbl = c_par;
		(void)++d;
	}

	return d;
}

/** does the record's block dominate the currently open block?
 *
 * a same-block record dominates: it was minted earlier in the block, and the
 * block's instructions keep their order. otherwise the record must be an
 * ANCESTOR: the current block's chain at the record's depth must BE the
 * record's block. a record from a sibling arm has the same depth but a
 * different ancestor there, so it is refused — that is the miscompile this
 * whole change is guarded against. */
static aclspv_bool_t s_dominates(
		aclspv_id_t		c_rec_lbl,
		aclspv_wrd_t		c_rec_depth,
		h_aclspv_ctx_t	h_ctx
		) {
	aclspv_id_t c_cur = aclcur_get_lbl_cur(h_ctx);
	aclspv_wrd_t c_cur_d;
	aclspv_wrd_t i;

	if(!c_cur || !c_rec_lbl)
		return 0;

	if(c_cur == c_rec_lbl)
		return 1;

	c_cur_d = s_lbl_depth(c_cur, h_ctx);

	/** a deeper (or equally deep) record cannot dominate a shallower block. */
	if(c_rec_depth >= c_cur_d)
		return 0;

	/** climb the current block's chain to the record's depth and compare. */
	for(i = 0; i < c_cur_d - c_rec_depth; ++i) {
		c_cur = s_lbl_parent(c_cur, h_ctx);

		if(!c_cur)
			return 0;
	}

	return (aclspv_bool_t)(c_cur == c_rec_lbl);
}

/** the bucket a signature hashes to. a cheap multiplicative mix over the six
 * fields: the signature is compared in full afterwards, so a collision only
 * costs one extra record in a chain. */
static aclspv_wrd_t s_sig_hash(
		aclspv_wrd_t	c_cls,
		aclspv_wrd_t	c_op,
		aclspv_id_t	c_ty,
		aclspv_id_t	c_o0,
		aclspv_id_t	c_o1,
		aclspv_id_t	c_o2,
		aclspv_wrd_t	c_cap) {
	aclspv_wrd_t h = 2166136261u;

	h = (h ^ c_cls) * 16777619u;
	h = (h ^ c_op) * 16777619u;
	h = (h ^ c_ty) * 16777619u;
	h = (h ^ c_o0) * 16777619u;
	h = (h ^ c_o1) * 16777619u;
	h = (h ^ c_o2) * 16777619u;

	return h & (c_cap - 1u);
}

/** the bucket table, or 0 when it has not been built. */
static aclspv_wrd_t* s_bkt(h_aclspv_ctx_t h_ctx) {
	return (aclspv_wrd_t*)h_ctx->m_opdedup_bkt.m_p;
}

/** build (or enlarge) the bucket table and REINDEX every record already
 * present. doubling keeps the bucket count near the record count, so a chain
 * stays short however long the body is. */
static aclspv_bool_t s_bkt_grow(h_aclspv_ctx_t h_ctx, aclspv_wrd_t c_need) {
	aclspv_wrd_t		c_cap = h_ctx->m_opdedup_bkt_cap
		? h_ctx->m_opdedup_bkt_cap : 64u;
	aclspv_wrd_t* ae2f_restrict	p;
	aclcur_opdedup_t* ae2f_restrict	rec;
	aclspv_wrd_t		i;

	while(c_cap < c_need)
		c_cap <<= 1;

	if(s_aclmem_cgrow2(
				&h_ctx->m_opdedup_bkt
				, c_cap
				, sizeof(aclspv_wrd_t)
				, ACLSPV_COMPILE_ALLOC_FAILED))
		return 1;

	h_ctx->m_opdedup_bkt_cap = c_cap;

	p = s_bkt(h_ctx);

	for(i = 0; i < c_cap; ++i)
		p[i] = ACLCUR_OPDEDUP_NIL;

	rec = (aclcur_opdedup_t*)h_ctx->m_opdedup.m_p;

	/** oldest first, so each insert lands at the head: the chains end up
	 * NEWEST first, which is the order the finder wants. */
	for(i = 0; i < h_ctx->m_opdedup_num; ++i) {
		const aclspv_wrd_t k = s_sig_hash(
				rec[i].m_cls, rec[i].m_op
				, rec[i].m_ty, rec[i].m_o0, rec[i].m_o1, rec[i].m_o2
				, c_cap);

		rec[i].m_bkt_next = p[k];
		p[k] = i;
	}

	return 0;
}

static aclspv_bool_t s_opdedup_grow1(h_aclspv_ctx_t h_ctx) {
	x_aclspv_vec* ae2f_restrict v = &h_ctx->m_opdedup;
	const aclspv_wrd_t c_cap = v->m_sz / (aclspv_wrd_t)sizeof(aclcur_opdedup_t);

	if(h_ctx->m_opdedup_num >= c_cap) {
		const aclspv_wrd_t c_neo = c_cap ? c_cap * 2u : 16u;

		if(c_neo <= c_cap
				|| s_aclmem_cgrow2(
					v
					, c_neo
					, sizeof(aclcur_opdedup_t)
					, ACLSPV_COMPILE_ALLOC_FAILED))
			return 0;
	}

	return 1;
}

ae2f_ccpure aclcur_id_t aclcur_opdedup_find(
		aclspv_wrd_t	c_cls,
		enum SpvOp_		c_op,
		aclty_id_t		c_ty,
		aclspv_id_t		c_o0,
		aclspv_id_t		c_o1,
		aclspv_id_t		c_o2,
		h_aclspv_ctx_t	h_ctx
		) {
	const aclcur_opdedup_t* ae2f_restrict rec =
		(const aclcur_opdedup_t* ae2f_restrict)h_ctx->m_opdedup.m_p;
	aclspv_wrd_t i;

	/** newest first: a deeper dominating record has the shorter live range,
	 * so probing reverse order prefers it. order only picks among legal hits,
	 * never correctness. */
	/** only this signature's chain, newest first. the table is built by the
	 * first add, so an empty one means nothing has been recorded yet. */
	unless(h_ctx->m_opdedup_bkt_cap)
		return 0;

	{
		const aclspv_wrd_t* ae2f_restrict p = s_bkt(h_ctx);
		const aclspv_wrd_t k = s_sig_hash(
				c_cls, (aclspv_wrd_t)c_op, c_ty, c_o0, c_o1, c_o2
				, h_ctx->m_opdedup_bkt_cap);

		for(i = p[k]; i != ACLCUR_OPDEDUP_NIL; i = rec[i].m_bkt_next) {
			if(rec[i].m_cls != c_cls || rec[i].m_op != (aclspv_wrd_t)c_op) continue;
			if(rec[i].m_ty != c_ty) continue;
			if(rec[i].m_o0 != c_o0 || rec[i].m_o1 != c_o1 || rec[i].m_o2 != c_o2) continue;

			/** the signature matches; the producer must still DOMINATE the
			 * use, so a shadowed record does not end the walk: an older one
			 * in a dominating block may still serve. */
			if(s_dominates(rec[i].m_lbl, rec[i].m_lbl_depth, h_ctx))
				return rec[i].m_id;
		}
	}

	return 0;
}

aclspv_bool_t aclcur_opdedup_add(
		aclspv_wrd_t	c_cls,
		enum SpvOp_		c_op,
		aclty_id_t		c_ty,
		aclspv_id_t		c_o0,
		aclspv_id_t		c_o1,
		aclspv_id_t		c_o2,
		aclspv_id_t		c_id,
		h_aclspv_ctx_t	h_ctx
		) {
	aclcur_opdedup_t* ae2f_restrict rec;

	if(!s_opdedup_grow1(h_ctx))
		return 0;

	rec = &((aclcur_opdedup_t* ae2f_restrict)h_ctx->m_opdedup.m_p)[h_ctx->m_opdedup_num];
	rec->m_cls	= c_cls;
	rec->m_op	= (aclspv_wrd_t)c_op;
	rec->m_ty	= c_ty;
	rec->m_o0	= c_o0;
	rec->m_o1	= c_o1;
	rec->m_o2	= c_o2;
	rec->m_id	= c_id;

	/** the dominance key the finder compares against. the depth is a plain
	 * word: a per-record vec would have no allocator inside this calloc'd
	 * table and would deref NULL on first growth. */
	rec->m_lbl	= aclcur_get_lbl_cur(h_ctx);
	rec->m_lbl_depth = s_lbl_depth(rec->m_lbl, h_ctx);

	/** link it at the head of its signature's chain. the table doubles when it
	 * would pass one record per bucket, so a chain stays O(1) on average; the
	 * reindex inside the grow walks the records once per doubling, which is
	 * amortised O(1) per add. */
	unless(s_bkt_grow(
				h_ctx
				, h_ctx->m_opdedup_num + 1u)) {
		(void)++h_ctx->m_opdedup_num;

		{
			aclspv_wrd_t* ae2f_restrict p = s_bkt(h_ctx);
			const aclspv_wrd_t k = s_sig_hash(
					c_cls, (aclspv_wrd_t)c_op, c_ty, c_o0, c_o1, c_o2
					, h_ctx->m_opdedup_bkt_cap);

			rec->m_bkt_next = p[k];
			p[k] = h_ctx->m_opdedup_num - 1u;
		}
	}

	return 1;
}

void aclcur_opdedup_reset(h_aclspv_ctx_t h_ctx) {
	h_ctx->m_opdedup_num = 0;
}
