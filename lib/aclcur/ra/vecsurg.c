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

/** @file aclcur/ra/vecsurg.c
 * the staged-graph helpers the guard and epilogue passes share.
 * see ./vecsurg.h.
 * */

#include "./vecsurg.h"
#include "../load/get.h"

/* ================================================================== */
/* reading the staged graph                                            */
/* ================================================================== */
/* ================================================================== */
/* reading the staged graph                                            */
/* ================================================================== */

/** the label node index of c_lbl in the stage, or 0xFFFFFFFF. */
aclspv_wrd_t	aclcur_vs_lbl_at(const aclcur_stage_t* rd_st, aclcur_lblid_t c_lbl) {
	aclspv_wrd_t i;
	const aclcur_t* p = (const aclcur_t*)rd_st->m_v.m_p;

	if(!rd_st || !rd_st->m_v.m_p)
		return 0xFFFFFFFFu;

	for(i = 0; i < rd_st->m_n; ++i)
		if(p[i].m_class == ACLCUR_LBL && p[i].m_id == c_lbl)
			return i;

	return 0xFFFFFFFFu;
}

/** the label id of the block that owns stage index c_at. */
aclcur_lblid_t	aclcur_vs_blk_of(const aclcur_stage_t* rd_st, aclspv_wrd_t c_at) {
	const aclcur_t* p = (const aclcur_t*)rd_st->m_v.m_p;
	aclspv_wrd_t i = c_at;

	for(;;) {
		if(p[i].m_class == ACLCUR_LBL)
			return p[i].m_id;
		if(i == 0)
			break;
		--i;
	}

	return 0;
}

/** the block extent [start, start + nop) of a label node. */
aclspv_wrd_t	aclcur_vs_blk_end(const aclcur_stage_t* rd_st, aclspv_wrd_t c_lbl_at) {
	const aclcur_t* p = (const aclcur_t*)rd_st->m_v.m_p;
	aclspv_wrd_t e;

	unless(p[c_lbl_at].m_class == ACLCUR_LBL)
		return c_lbl_at;

	e = c_lbl_at + p[c_lbl_at].m_d.m_lbl.m_nop;

	if(e > rd_st->m_n)
		e = rd_st->m_n;

	return e;
}

/* ================================================================== */
/* building nodes in the stage                                         */
/* ================================================================== */

/** count one node into the block of its label: the block's m_nop is the
 * member count offset every block-tail computation reads. */
void	aclcur_vs_count_member(aclcur_stage_t* wr_st, aclcur_lblid_t c_lbl) {
	aclspv_wrd_t at = aclcur_vs_lbl_at(wr_st, c_lbl);
	aclcur_t* p = (aclcur_t*)wr_st->m_v.m_p;

	if(at != 0xFFFFFFFFu && p[at].m_class == ACLCUR_LBL)
		(void)++p[at].m_d.m_lbl.m_nop;
}

/** initialise a LBL node with c_ref incoming edges. */
void	aclcur_vs_lbl_init(aclcur_t* p, aclcur_lblid_t c_id, aclspv_wrd_t c_ref) {
	aclmemzero(p, sizeof(*p));
	p->m_class		= ACLCUR_LBL;
	p->m_id			= c_id;
	p->m_lbl		= c_id;
	p->m_d.m_lbl.m_nop	= 1u;
	p->m_d.m_lbl.m_pred_slot = ACLCUR_IDX_INVAL;
	p->m_num_ref		= c_ref;
}

/** fill an OP2 value node. */
void	aclcur_vs_op2_init(
		aclcur_t*		p,
		aclspv_vid_t		c_id,
		aclcur_lblid_t		c_lbl,
		aclty_id_t		c_ty,
		aclspv_wrd_t		c_op,
		aclspv_vid_t		c_o0,
		aclspv_vid_t		c_o1) {
	aclmemzero(p, sizeof(*p));
	p->m_class		= ACLCUR_OP2;
	p->m_id			= c_id;
	p->m_val		= c_id;
	p->m_ty			= c_ty;
	p->m_lbl		= c_lbl;
	p->m_flag0		= aclcur_flag0(ACLCUR_FLAG0_VALUE);
	p->m_d.m_op.m_op	= (enum SpvOp_)c_op;
	p->m_d.m_op.m_o[0]	= c_o0;
	p->m_d.m_op.m_o[1]	= c_o1;
	p->m_num_ref		= 1u;
}

/** fill one entry of a standalone (PHI_SELF) phi chain. */
void	aclcur_vs_phi_init(
		aclcur_t*		p,
		aclspv_vid_t		c_id,
		aclcur_lblid_t		c_lbl,
		aclty_id_t		c_ty,
		aclspv_vid_t		c_val,
		aclcur_lblid_t		c_pred,
		aclcur_phinid_t		c_head) {
	aclmemzero(p, sizeof(*p));
	p->m_class		= ACLCUR_PHI;
	p->m_id			= c_id;
	p->m_val		= c_id;
	p->m_ty			= c_ty;
	p->m_lbl		= c_lbl;
	p->m_d.m_phi.m_val	= c_val;
	p->m_d.m_phi.m_lbl	= c_pred;
	p->m_d.m_phi.m_nxt	= 0;
	p->m_d.m_phi.m_reg	= 0;
	p->m_d.m_phi.m_head	= c_head;
	p->m_flag0		= aclcur_flag0(ACLCUR_FLAG0_VALUE)
		| aclcur_flag0_phi(ACLCUR_FLAG0_PHI_SELF);
}

/* ================================================================== */
/* the clone                                                           */
/* ================================================================== */

/** the clone's old->new id map: one entry per node of the cloned block, by
 * the node's POSITION in the block (c_lo = 0). a node's id is only renamed
 * when it carries one, and the entry says which new id replaced it. */
typedef struct s_map {
	x_aclspv_vec	m_v;
	aclspv_wrd_t	m_n;
} s_map_t;

static aclspv_id_t s_map_at(const s_map_t* rd_m, aclspv_wrd_t c_i) {
	const aclspv_id_t* p;

	if(!rd_m->m_v.m_p || c_i >= rd_m->m_n)
		return 0;

	p = (const aclspv_id_t*)rd_m->m_v.m_p;
	return p[c_i];
}

/** the fresh id for the node at position c_i of the cloned block, drawn on
 * first use (0 on failure). */
static aclspv_id_t s_map_get(
		s_map_t* ae2f_restrict	rdwr_m,
		aclspv_wrd_t		c_i,
		h_aclspv_ctx_t		h_ctx) {
	aclspv_id_t* p;
	aclspv_id_t nid;

	if(c_i >= rdwr_m->m_n)
		return 0;

	p = (aclspv_id_t*)rdwr_m->m_v.m_p;

	if(p[c_i])
		return p[c_i];

	nid = aclctx_newid(h_ctx);

	if(nid)
		p[c_i] = nid;

	return nid;
}

/** the mapped id of c_old when c_old is defined by the block being cloned
 * (rd_src[i].m_id == c_old); otherwise c_old itself. c_old_idx is replaced by
 * c_new_idx. */
static aclspv_id_t s_map_apply(
		const s_map_t*		rd_m,
		const aclcur_t*		rd_src,
		aclspv_wrd_t		c_len,
		aclspv_id_t		c_old,
		aclspv_id_t		c_old_idx,
		aclspv_id_t		c_new_idx) {
	aclspv_wrd_t i;

	if(c_old_idx && c_old == c_old_idx)
		return c_new_idx;

	for(i = 0; i < c_len; ++i) {
		if(rd_src[i].m_id == c_old) {
			const aclspv_id_t c_new = s_map_at(rd_m, i);

			return c_new ? c_new : c_old;
		}
	}

	return c_old;
}

/** close the exit block: if its last member is not a terminator (the plain
 * fall-off return the emit pass synthesizes only for the LAST buffer block),
 * append an explicit one so the block stays well-formed once other blocks
 * follow it in the buffer.
 *
 * @return 1 on success. */
aclspv_bool_t	aclcur_vs_close_exit(
		aclcur_stage_t*		wr_st,
		aclcur_lblid_t		c_exit,
		h_aclspv_ctx_t		h_ctx) {
	const aclspv_wrd_t at = aclcur_vs_lbl_at(wr_st, c_exit);
	aclspv_wrd_t end;
	aclcur_t* q;
	aclspv_id_t c_id;

	if(at == 0xFFFFFFFFu)
		return 1;

	end = aclcur_vs_blk_end(wr_st, at);

	unless(end > at)
		return 1;

	q = &((aclcur_t*)wr_st->m_v.m_p)[end - 1u];

	switch(q->m_class) {
		case ACLCUR_J:
		case ACLCUR_JC:
		case ACLCUR_SW:
		case ACLCUR_RET:
		case ACLCUR_UNREACHABLE:
			return 1;
		default:
			break;
	}

	c_id = aclctx_newid(h_ctx);

	unless(c_id)
		return 0;

	if(aclcur_stage_insert(wr_st, end, 1u) == 0xFFFFFFFFu)
		return 0;

	q = &((aclcur_t*)wr_st->m_v.m_p)[end];
	aclmemzero(q, sizeof(*q));
	q->m_class	= ACLCUR_RET;
	q->m_id		= c_id;
	q->m_lbl	= c_exit;
	q->m_val	= 0;

	{
		aclspv_wrd_t lat = aclcur_vs_lbl_at(wr_st, c_exit);
		aclspv_wrd_t i;
		aclcur_t* p = (aclcur_t*)wr_st->m_v.m_p;

		if(lat != 0xFFFFFFFFu)
			++p[lat].m_d.m_lbl.m_nop;

		/* the function has an explicit return now: the function-level
		 * flag the emitter reads to decide whether it still owes a fall-off
		 * OpReturn lives on the root label. */
		for(i = 0; i < wr_st->m_n; ++i) {
			if(p[i].m_class == ACLCUR_LBL
					&& (p[i].m_flag0 & aclcur_flag0_lbl(ACLCUR_FLAG0_LBL_ROOT))) {
				p[i].m_d.m_lbl.m_fnret = 1;
				break;
			}
		}
	}

	return 1;
}

/** clone block [c_lo, c_hi) at the tail of the stage under fresh ids.
 *
 * the id map is a growable vector with one entry per node of the block: any
 * body size works, and the cost is linear in the block.
 *
 * @return the first cloned index, or 0xFFFFFFFF on failure. */
aclspv_wrd_t	aclcur_vs_clone_block(
		aclcur_stage_t* ae2f_restrict	wr_st,
		aclspv_wrd_t			c_lo,
		aclspv_wrd_t			c_hi,
		aclspv_vid_t			c_old_idx,
		aclspv_vid_t			c_new_idx,
		aclcur_lblid_t			c_new_lbl,
		h_aclspv_ctx_t			h_ctx) {
	aclspv_wrd_t	out;
	aclspv_wrd_t	len;
	aclspv_wrd_t	i;
	s_map_t		map;
	aclcur_t*	p;
	aclcur_t*	pclone;

	if(c_hi <= c_lo || c_hi > wr_st->m_n)
		return 0xFFFFFFFFu;

	len = c_hi - c_lo;

	aclmemzero(&map, sizeof(map));
	aclmem_init(&map.m_v, h_ctx);

	if(s_aclmem_cgrow2(&map.m_v, len, sizeof(aclspv_id_t)
				, ACLSPV_COMPILE_ALLOC_FAILED)) {
		aclmem_fini(&map.m_v);
		return 0xFFFFFFFFu;
	}

	aclmemzero(map.m_v.m_p
			, (aclspv_wrd_t)(len * (aclspv_wrd_t)sizeof(aclspv_id_t)));
	map.m_n = len;

	out = aclcur_stage_append(wr_st, len);

	if(out == 0xFFFFFFFFu) {
		aclmem_fini(&map.m_v);
		return 0xFFFFFFFFu;
	}

	p = (aclcur_t*)wr_st->m_v.m_p;

	/* pass 1: copy, remap the block label and give each def a fresh id. */
	for(i = 0; i < len; ++i) {
		aclcur_t src = p[c_lo + i];
		aclcur_t* q = &p[out + i];

		*q = src;
		q->m_lbl = c_new_lbl;

		if(src.m_class == ACLCUR_LBL) {
			aclcur_vs_lbl_init(q, c_new_lbl, 0);
			q->m_d.m_lbl.m_nop = len;
			continue;
		}

		/* EVERY node with an id gets a fresh one: an STORE or a JC keeps its
		 * id too, and two buffer nodes with one id would make the id map
		 * (rebuilt from the buffer after the swap) ambiguous. */
		if(src.m_id) {
			aclspv_id_t nid = s_map_get(&map, i, h_ctx);

			unless(nid) {
				aclmem_fini(&map.m_v);
				return 0xFFFFFFFFu;
			}

			q->m_id = nid;

			if(src.m_val == src.m_id)
				q->m_val = nid;

			q->m_num_ref = 0;
		}
	}

	p = (aclcur_t*)wr_st->m_v.m_p;
	/* the SOURCE block: id lookup for the operand remap. */
	pclone = &p[c_lo];

	/* pass 2: rewrite every operand through the map. */
	for(i = 0; i < len; ++i) {
		aclcur_t* q = &p[out + i];
		aclspv_wrd_t k;

		/* a STORE carries the stored value in m_val, and a RET the returned
		 * value: both are value ids to remap. */
		if(q->m_class == ACLCUR_STORE && q->m_val)
			q->m_val = s_map_apply(&map, pclone, len, q->m_val
					, c_old_idx, c_new_idx);

		if(q->m_class == ACLCUR_RET && q->m_val)
			q->m_val = s_map_apply(&map, pclone, len, q->m_val
					, c_old_idx, c_new_idx);

		switch(q->m_class) {
			case ACLCUR_OP1:
			case ACLCUR_OP2:
			case ACLCUR_OP3:
			case ACLCUR_OPX:
				for(k = 0; k < 3; ++k) {
					const aclspv_id_t c_o = q->m_d.m_op.m_o[k];

					if(c_o)
						q->m_d.m_op.m_o[k] = s_map_apply(&map
								, pclone, len, c_o
								, c_old_idx, c_new_idx);
				}
				break;

			case ACLCUR_LOAD:
				if(q->m_d.m_load.m_addr)
					q->m_d.m_load.m_addr = s_map_apply(&map
							, pclone, len
							, q->m_d.m_load.m_addr
							, c_old_idx, c_new_idx);
				if(q->m_d.m_load.m_reg)
					q->m_d.m_load.m_reg = s_map_apply(&map
							, pclone, len
							, q->m_d.m_load.m_reg
							, c_old_idx, c_new_idx);
				break;

			case ACLCUR_STORE:
				if(q->m_d.m_store.m_addr)
					q->m_d.m_store.m_addr = s_map_apply(&map
							, pclone, len
							, q->m_d.m_store.m_addr
							, c_old_idx, c_new_idx);
				if(q->m_d.m_store.m_reg)
					q->m_d.m_store.m_reg = s_map_apply(&map
							, pclone, len
							, q->m_d.m_store.m_reg
							, c_old_idx, c_new_idx);
				break;

			case ACLCUR_REG:
				if(q->m_d.m_reg.m_id_idx)
					q->m_d.m_reg.m_id_idx = s_map_apply(&map
							, pclone, len
							, q->m_d.m_reg.m_id_idx
							, c_old_idx, c_new_idx);
				break;

			default:
				break;
		}
	}

	aclmem_fini(&map.m_v);

	/* pass 3: refcounts. every operand of the clone naming a stage node bumps
	 * that node's count (the emit pass elides an unreferenced op or load). */
	for(i = 0; i < len; ++i) {
		aclcur_t* q = &((aclcur_t*)wr_st->m_v.m_p)[out + i];
		aclspv_wrd_t k;

		switch(q->m_class) {
			case ACLCUR_OP1:
			case ACLCUR_OP2:
			case ACLCUR_OP3:
			case ACLCUR_OPX:
				for(k = 0; k < 3; ++k) {
					const aclspv_id_t c_o = q->m_d.m_op.m_o[k];
					aclspv_wrd_t at;

					if(!c_o)
						continue;

					at = aclcur_stage_find(wr_st, c_o);

					if(at != 0xFFFFFFFFu)
						++((aclcur_t*)wr_st->m_v.m_p)[at].m_num_ref;
				}
				break;

			case ACLCUR_LOAD:
				aclcur_stage_ref(wr_st, q->m_d.m_load.m_addr);
				aclcur_stage_ref(wr_st, q->m_d.m_load.m_reg);
				break;

			case ACLCUR_STORE:
				aclcur_stage_ref(wr_st, q->m_d.m_store.m_addr);
				aclcur_stage_ref(wr_st, q->m_d.m_store.m_reg);
				aclcur_stage_ref(wr_st, q->m_val);
				break;

			case ACLCUR_REG:
				aclcur_stage_ref(wr_st, q->m_d.m_reg.m_id_idx);
				break;

			default:
				break;
		}
	}

	return out;
}


/** is c_val the literal one? returns its node id through *wr_lit. */
aclspv_bool_t	aclcur_vs_is_lit_one(aclspv_vid_t c_val, h_aclspv_ctx_t h_ctx, aclspv_vid_t* wr_lit) {
	aclcur_lit_t L;

	if(!c_val)
		return 0;

	L = aclcur_get_load_lit(c_val, h_ctx);

	if((L.m_mask & ACLTRL_MASK_LTRL) == ACLTRL_MASK_LTRL
			&& (aclspv_wrd_t)L.m_lit.m_u64 == 1u) {
		if(wr_lit)
			*wr_lit = c_val;
		return 1;
	}

	return 0;
}

/** read the loop's shape from the staged (== live) buffer. */
aclspv_bool_t	aclcur_vs_shape_of(
		aclcur_vec_cand_t*		rd_c,
		const aclcur_stage_t*		rd_st,
		aclcur_vs_shape_t* ae2f_restrict	wr_sh,
		h_aclspv_ctx_t			h_ctx) {
	const aclcur_t* p = (const aclcur_t*)rd_st->m_v.m_p;
	aclspv_wrd_t i;

	aclmemzero(wr_sh, sizeof(*wr_sh));
	wr_sh->m_header	= rd_c->m_header;
	wr_sh->m_latch	= rd_c->m_latch;
	wr_sh->m_exit	= rd_c->m_exit;

	wr_sh->m_hd_idx = aclcur_vs_lbl_at(rd_st, rd_c->m_header);

	if(wr_sh->m_hd_idx == 0xFFFFFFFFu)
		return 0;

	/* the header's terminator: a JC with the loop's merge/continue. */
	{
		const aclspv_wrd_t hend = aclcur_vs_blk_end(rd_st, wr_sh->m_hd_idx);
		const aclcur_t* pterm;

		if(hend <= wr_sh->m_hd_idx + 1u)
			return 0;

		pterm = &p[hend - 1u];

		unless(pterm->m_class == ACLCUR_JC)
			return 0;

		unless(pterm->m_d.m_jc.m_merge == rd_c->m_exit
				&& pterm->m_d.m_jc.m_continue == rd_c->m_latch)
			return 0;

		if(pterm->m_d.m_jc.m_lbl_true == rd_c->m_exit)
			wr_sh->m_body = pterm->m_d.m_jc.m_lbl_false;
		else if(pterm->m_d.m_jc.m_lbl_false == rd_c->m_exit)
			wr_sh->m_body = pterm->m_d.m_jc.m_lbl_true;
		else
			return 0;

		/* the body is neither the header, the latch nor the exit. (the dom
		 * analysis may predate a rewriting pass's swap, so the answer is the
		 * shape itself, not a dominance query.) */
		if(wr_sh->m_body == rd_c->m_header
				|| wr_sh->m_body == rd_c->m_exit)
			return 0;

		if(wr_sh->m_body == rd_c->m_latch)
			return 0;

		wr_sh->m_body_lo = aclcur_vs_lbl_at(rd_st, wr_sh->m_body);

		if(wr_sh->m_body_lo == 0xFFFFFFFFu)
			return 0;

		wr_sh->m_body_hi = aclcur_vs_blk_end(rd_st, wr_sh->m_body_lo);

		/* the body ends in an unconditional branch to the latch and holds
		 * no nested label. */
		{
			const aclcur_t* pbt = &p[wr_sh->m_body_hi - 1u];

			unless(pbt->m_class == ACLCUR_J
					&& pbt->m_d.m_j.m_lbl == rd_c->m_latch)
				return 0;
		}

		for(i = wr_sh->m_body_lo + 1u; i < wr_sh->m_body_hi; ++i)
			if(p[i].m_class == ACLCUR_LBL)
				return 0;
	}

	/* the latch: a J to the header and exactly one OpIAdd advancing the
	 * induction value by one. */
	{
		const aclspv_wrd_t lat = aclcur_vs_lbl_at(rd_st, rd_c->m_latch);
		aclspv_wrd_t lend;
		aclspv_bool_t hit_add = 0;

		if(lat == 0xFFFFFFFFu)
			return 0;

		lend = aclcur_vs_blk_end(rd_st, lat);

		if(lend <= lat + 1u)
			return 0;

		unless(p[lend - 1u].m_class == ACLCUR_J
				&& p[lend - 1u].m_d.m_j.m_lbl == rd_c->m_header)
			return 0;

		for(i = lat + 1u; i < lend - 1u; ++i) {
			const aclcur_t* q = &p[i];

			unless(q->m_class == ACLCUR_OP2
					&& q->m_d.m_op.m_op == SpvOpIAdd)
				continue;

			if(q->m_d.m_op.m_o[0] == rd_c->m_iv_val
					|| q->m_d.m_op.m_o[1] == rd_c->m_iv_val) {
				const aclspv_id_t c_oth
					= (q->m_d.m_op.m_o[0] == rd_c->m_iv_val)
					? q->m_d.m_op.m_o[1]
					: q->m_d.m_op.m_o[0];

				{
					aclcur_lit_t L = aclcur_get_load_lit(c_oth, h_ctx);

					unless((L.m_mask & ACLTRL_MASK_LTRL)
							== ACLTRL_MASK_LTRL)
						return 0;
				}

				wr_sh->m_step = c_oth;

				if(hit_add)
					return 0;

				wr_sh->m_iv_next = q->m_val;
				hit_add = 1;
			}
		}

		unless(hit_add)
			return 0;
	}

	/* the unique out-of-loop predecessor of the header. */
	{
		aclspv_id_t pre = 0;
		aclspv_wrd_t pre_at = 0xFFFFFFFFu;

		for(i = 0; i < rd_st->m_n; ++i) {
			const aclcur_t* q = &p[i];
			aclspv_bool_t hit = 0;

			if(q->m_class == ACLCUR_J)
				hit = (q->m_d.m_j.m_lbl == rd_c->m_header);
			else if(q->m_class == ACLCUR_JC)
				hit = (q->m_d.m_jc.m_lbl_true == rd_c->m_header
						|| q->m_d.m_jc.m_lbl_false == rd_c->m_header);
			else
				continue;

			unless(hit)
				continue;

			{
				const aclspv_id_t blk = aclcur_vs_blk_of(rd_st, i);

				/* edges from the loop's own blocks (the latch's back edge,
				 * the header itself) are not the preheader's. */
				if(blk == rd_c->m_header || blk == rd_c->m_latch
						|| blk == wr_sh->m_body)
					continue;

				if(pre && pre != blk)
					return 0;

				pre = blk;
				pre_at = i;
			}
		}

		unless(pre)
			return 0;

		unless(p[pre_at].m_class == ACLCUR_J)
			return 0;

		wr_sh->m_pre = pre;
		wr_sh->m_pre_term_at = pre_at;
	}

	/* the header phi's preheader entry: the initial value. */
	{
		const aclspv_wrd_t hend = aclcur_vs_blk_end(rd_st, wr_sh->m_hd_idx);
		aclspv_bool_t has_head = 0;

		for(i = wr_sh->m_hd_idx + 1u; i < hend; ++i) {
			const aclcur_t* q = &p[i];

			unless(q->m_class == ACLCUR_PHI)
				continue;

			unless(q->m_val == rd_c->m_iv_val)
				continue;

			if(q->m_d.m_phi.m_head == q->m_id)
				has_head = 1;

			if(q->m_d.m_phi.m_lbl == wr_sh->m_pre) {
				wr_sh->m_init = q->m_d.m_phi.m_val;
				wr_sh->m_phi_pre_at = i;
			}
		}

		unless(has_head && wr_sh->m_init && wr_sh->m_step)
			return 0;
	}

	return 1;
}

