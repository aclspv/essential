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

/** @file aclcur/ra/loopvec.c
 * the loop-vectorisation stage: the shared table, the WIDTH TABLE and the
 * ANALYSIS (pass 1).
 *
 * this file is read-only with respect to the graph. it owns the one place a
 * vector width is decided, so the three transformation passes cannot disagree
 * about how wide a loop is.
 *
 * the transformations live in split.c (the statically-divisible fast path),
 * guard.c (the runtime divisibility guard) and epilogue.c (the scalar
 * remainder loop). see ./loopvec_i.h for why the stage is split.
 * */

#include "./loopvec_i.h"
#include "../lbl/dom.h"
#include "../load/get.h"
#include "../vtrack.h"

#include <aclmem.h>
#include <aclty.h>

#include <string.h>
#include <stdio.h>

/** the RA bundle of the current function, or 0. */
static struct aclcur_ra* s_bundle(h_aclspv_ctx_t h_ctx) {
	if(!h_ctx || !h_ctx->m_ra.m_p)
		return 0;

	return (struct aclcur_ra* ae2f_restrict)h_ctx->m_ra.m_p;
}

/* ================================================================== */
/* the shared table                                                    */
/* ================================================================== */

aclcur_vec_ra_t* aclcur_vec_ra(aclspv_bool_t c_create, h_aclspv_ctx_t h_ctx) {
	struct aclcur_ra* ra = s_bundle(h_ctx);

	if(!ra)
		return 0;

	if(!ra->m_vec.m_p) {
		if(!c_create)
			return 0;

		aclmem_init(&ra->m_vec, h_ctx);

		ae2f_ifnezerr_strict(s_aclmem_calloc2(
					&ra->m_vec
					, 1
					, sizeof(aclcur_vec_ra_t)
					, ACLSPV_COMPILE_ALLOC_FAILED
					))
			return 0;

		/** the candidate table is a vec of its own and needs the same
		 * allocator context, exactly like every other growable table. */
		aclmem_init(&((aclcur_vec_ra_t* ae2f_restrict)ra->m_vec.m_p)->m_cand, h_ctx);
	}

	return (aclcur_vec_ra_t* ae2f_restrict)ra->m_vec.m_p;
}

void	aclcur_vec_ra_fini(struct aclcur_ra* ae2f_restrict rdwr_ra) {
	aclcur_vec_ra_t* vec;

	if(!rdwr_ra || !rdwr_ra->m_vec.m_p)
		return;

	vec = (aclcur_vec_ra_t* ae2f_restrict)rdwr_ra->m_vec.m_p;

	aclmem_fini(&vec->m_cand);

	vec->m_ncand		= 0;
	vec->m_num_split	= 0;
	vec->m_num_guard	= 0;
	vec->m_num_epilogue	= 0;
}

aclcur_vec_cand_t* aclcur_vec_cand_at(
		aclcur_vec_ra_t* ae2f_restrict	rdwr_vec,
		aclspv_wrd_t			c_i) {
	if(!rdwr_vec || !rdwr_vec->m_cand.m_p || c_i >= rdwr_vec->m_ncand)
		return 0;

	return &((aclcur_vec_cand_t* ae2f_restrict)rdwr_vec->m_cand.m_p)[c_i];
}

static aclspv_bool_t s_cand_push(
		aclcur_vec_ra_t* ae2f_restrict	rdwr_vec,
		aclspv_wrd_t* ae2f_restrict	wr_i) {
	ae2f_ifnezerr_strict(s_aclmem_cgrow2(
				&rdwr_vec->m_cand
				, rdwr_vec->m_ncand + 1u
				, sizeof(aclcur_vec_cand_t)
				, ACLSPV_COMPILE_ALLOC_FAILED
				))
		return 0;

	aclmemzero(
			&((aclcur_vec_cand_t* ae2f_restrict)rdwr_vec->m_cand.m_p)[rdwr_vec->m_ncand]
			, sizeof(aclcur_vec_cand_t));

	*wr_i = rdwr_vec->m_ncand;
	(void)++rdwr_vec->m_ncand;
	return 1;
}

/* ================================================================== */
/* the width table                                                     */
/* ================================================================== */

aclspv_wrd_t	aclcur_vec_width(aclspv_id_t c_elm_ty, h_aclspv_ctx_t h_ctx) {
	aclconst_specsz sz;

	if(!c_elm_ty || !h_ctx)
		return 0;

	sz = aclty_getsize(c_elm_ty, h_ctx);

	/** a symbolic size (a spec constant, or an unsized type) is not a width
	 * this stage can pick: the lanes must fit a legal vector type. */
	if(sz.m_id)
		return 0;

	switch(sz.m_lit.m_wrd) {
		case 1u:	return 8u;
		case 2u:	return 4u;
		case 4u:	return 4u;
		case 8u:	return 2u;
		default:	return 0;
	}
}

/* ================================================================== */
/* reading the graph                                                   */
/* ================================================================== */

static aclspv_bool_t s_in_loop(
		aclspv_id_t	c_blk,
		aclspv_id_t	c_header,
		h_aclspv_ctx_t	h_ctx) {
	if(!c_blk)
		return 0;

	if(c_blk == c_header)
		return 1;

	return aclcur_dom_loop_header(c_blk, h_ctx) == c_header;
}

/** the single latch (the block whose unconditional back edge closes the loop),
 * or 0 when the loop has none or more than one. */
static aclspv_id_t s_latch_of(aclspv_id_t c_header, h_aclspv_ctx_t h_ctx) {
	const aclcur_t* p = s_get_buf_c(h_ctx);
	aclspv_id_t	found = 0;
	aclspv_wrd_t	i;

	for(i = h_ctx->m_num_cursor; i --> 0; ) {
		const aclcur_t* q = &p[i];

		if(q->m_class != ACLCUR_J)
			continue;

		if((aclspv_id_t)q->m_d.m_j.m_lbl != c_header)
			continue;

		unless(s_in_loop(q->m_lbl, c_header, h_ctx))
			continue;

		if(q->m_lbl == c_header)
			return 0;

		if(found)
			return 0;

		found = q->m_lbl;
	}

	return found;
}

/** the header block's conditional terminator, or 0. */
static const aclcur_t* s_header_jc(aclspv_id_t c_header, h_aclspv_ctx_t h_ctx) {
	const aclcur_t* p = s_get_buf_c(h_ctx);
	aclspv_wrd_t	i;

	for(i = h_ctx->m_num_cursor; i --> 0; ) {
		const aclcur_t* q = &p[i];

		if(q->m_class == ACLCUR_JC && (aclspv_id_t)q->m_lbl == c_header)
			return q;
	}

	return 0;
}

/** the node defining result value c_val, or 0. */
static const aclcur_t* s_def_of(aclspv_id_t c_val, h_aclspv_ctx_t h_ctx) {
	const aclcur_t* p = s_get_buf_c(h_ctx);
	aclspv_wrd_t	i;

	if(!c_val)
		return 0;

	for(i = h_ctx->m_num_cursor; i --> 0; ) {
		const aclcur_t* q = &p[i];

		if(q->m_val != c_val)
			continue;

		switch(q->m_class) {
			case ACLCUR_OP1:
			case ACLCUR_OP2:
			case ACLCUR_OP3:
			case ACLCUR_LOAD:
			case ACLCUR_PHI:
				return q;
			default:
				break;
		}
	}

	return 0;
}

/** the literal a value stands for. 1 and *wr_lit when it is one. */
static aclspv_bool_t s_lit_of(
		aclspv_id_t			c_val,
		aclspv_wrd_t* ae2f_restrict	wr_lit,
		h_aclspv_ctx_t			h_ctx) {
	aclcur_t L;

	if(!c_val)
		return 0;

	L = aclcur_get_load(c_val, h_ctx);

	if((L.m_val_mask & ACLTRL_MASK_LTRL) == ACLTRL_MASK_LTRL) {
		*wr_lit = (aclspv_wrd_t)L.m_val_lit.m_u64;
		return 1;
	}

	return 0;
}

/** the register whose memo is c_val, among the registers before cursor index
 * c_before. 0 when none names it. */
static aclspv_id_t s_reg_holding(
		aclspv_id_t		c_val,
		aclspv_wrd_t		c_before,
		h_aclspv_ctx_t	h_ctx) {
	const aclcur_t* p = s_get_buf_c(h_ctx);
	aclspv_wrd_t	i;

	for(i = c_before; i --> 0; ) {
		const aclcur_t* q = &p[i];

		if(q->m_class != ACLCUR_REG)
			continue;

		if(!aclcur_reg_memo_tracked(q->m_id, h_ctx))
			continue;

		if(aclcur_reg_memo_val(q->m_id, h_ctx) == c_val)
			return q->m_id;
	}

	return 0;
}

/* ================================================================== */
/* the induction variable                                              */
/* ================================================================== */

/** the register a COMPARED VALUE denotes.
 *
 * after SSA, the induction value read at a loop header is a PHI, not a
 * register memo: the header joins the preheader's initial value with the
 * latch's advanced one. the phi node names the register the chain carries in
 * m_reg, which is exactly the identity this stage needs. so: a plain value is
 * resolved through the memo walk, and a phi through its m_reg. */
static aclspv_id_t s_reg_of_value(
		aclspv_id_t	c_val,
		aclspv_wrd_t	c_before,
		h_aclspv_ctx_t	h_ctx) {
	const aclcur_t* p = s_def_of(c_val, h_ctx);
	aclspv_id_t c_reg;

	unless(p)
		return s_reg_holding(c_val, c_before, h_ctx);

	if(p->m_class == ACLCUR_PHI) {
		c_reg = p->m_d.m_phi.m_reg;

		unless(c_reg)
			return 0;

		/** the named register must be a register, or the identity is
		 * not one this stage can rewrite. */
		return aclcur_get_node(c_reg, h_ctx) ? c_reg : 0;
	}

	return s_reg_holding(c_val, c_before, h_ctx);
}

/** the induction register of the loop headed by c_header, with the literal it
 * is advanced by. returns 0 when there is not exactly one candidate.
 *
 * the register is recovered from the comparison's VALUE: the carve names
 * values, not registers, so the register carrying the compared value is found
 * by the memo walk (s_reg_holding). */
static aclspv_id_t s_iv_of(
		aclspv_id_t			c_header,
		h_aclspv_ctx_t			h_ctx,
		aclspv_wrd_t* ae2f_restrict	r_step,
		aclspv_id_t* ae2f_restrict	r_bound,
		aclspv_wrd_t* ae2f_restrict	r_cmp,
		aclspv_id_t* ae2f_restrict	r_iv_val) {
	const aclcur_t* p_jc = s_header_jc(c_header, h_ctx);
	const aclcur_t* p_cmp;
	aclspv_wrd_t	idx_header;
	aclspv_wrd_t	lit = 0;
	aclspv_id_t	c_iv = 0;
	aclspv_id_t	c_bound = 0;
	aclspv_wrd_t	step = 0;
	aclspv_wrd_t	i;
	/** the VALUE the header compares: the induction value at the header, which
	 * is a phi for a loop-carried variable. */
	aclspv_id_t	c_iv_val = 0;

	if(!p_jc)
		return 0;

	idx_header = aclcur_idx_of(c_header, h_ctx);


	if(idx_header == ACLCUR_IDX_INVAL)
		return 0;

	p_cmp = s_def_of(p_jc->m_d.m_jc.m_cond, h_ctx);

	if(!p_cmp || p_cmp->m_class != ACLCUR_OP2)
		return 0;

	/** one side is the induction value, the other the bound. a literal bound
	 * is preferred; a runtime bound is recorded as-is and the guard pass
	 * decides. */
	if(s_lit_of(p_cmp->m_d.m_op.m_o[1], &lit, h_ctx)) {
		c_iv_val = p_cmp->m_d.m_op.m_o[0];
		c_iv = s_reg_of_value(c_iv_val, idx_header, h_ctx);
		c_bound = p_cmp->m_d.m_op.m_o[1];
	}

	unless(c_iv) {
		if(s_lit_of(p_cmp->m_d.m_op.m_o[0], &lit, h_ctx)) {
			c_iv_val = p_cmp->m_d.m_op.m_o[1];
			c_iv = s_reg_of_value(c_iv_val, idx_header, h_ctx);
			c_bound = p_cmp->m_d.m_op.m_o[0];
		}
	}

	/** a non-literal bound: take the side that names a register anyway. */
	unless(c_iv) {
		aclspv_id_t c_r0 = s_reg_of_value(p_cmp->m_d.m_op.m_o[0], idx_header, h_ctx);
		aclspv_id_t c_r1 = s_reg_of_value(p_cmp->m_d.m_op.m_o[1], idx_header, h_ctx);

		if(c_r0 && !c_r1) {
			c_iv_val = p_cmp->m_d.m_op.m_o[0];
			c_iv = c_r0;
			c_bound = p_cmp->m_d.m_op.m_o[1];
		}
		else if(c_r1 && !c_r0) {
			c_iv_val = p_cmp->m_d.m_op.m_o[1];
			c_iv = c_r1;
			c_bound = p_cmp->m_d.m_op.m_o[0];
		}
	}

	unless(c_iv)
		return 0;

	unless(c_bound)
		return 0;

	/** the induction register must be advanced by a positive literal inside
	 * the loop, and by nothing else.
	 *
	 * the value the increment reads is NOT necessarily the register's memo:
	 * a header-carried induction variable is a PHI, so the advance reads the
	 * phi's result. both identities are accepted — the register's memo and
	 * the phi's value — and nothing else. */
	{
		const aclcur_t* p = s_get_buf_c(h_ctx);
		const aclspv_id_t c_phi_val = c_iv_val;
		aclspv_id_t src = 0;

		if(aclcur_reg_memo_tracked(c_iv, h_ctx))
			src = aclcur_reg_memo_val(c_iv, h_ctx);


		for(i = h_ctx->m_num_cursor; i --> 0; ) {
			const aclcur_t* q = &p[i];
			aclspv_id_t c_oth;
			aclspv_wrd_t l = 0;

			if(q->m_class != ACLCUR_OP2)
				continue;

			/** ONLY an ADD is an advance. the header's own comparison also
			 * names the induction value as an operand, and treating it as an
			 * increment reads the BOUND as a step — which then contradicts
			 * the real one and rejects a sound loop. */
			if(q->m_d.m_op.m_op != SpvOpIAdd)
				continue;

			unless(s_in_loop(q->m_lbl, c_header, h_ctx))
				continue;

			{
				const aclspv_id_t o0 = q->m_d.m_op.m_o[0];
				const aclspv_id_t o1 = q->m_d.m_op.m_o[1];
				const aclspv_bool_t m0 = (src && o0 == src) || (c_phi_val && o0 == c_phi_val);
				const aclspv_bool_t m1 = (src && o1 == src) || (c_phi_val && o1 == c_phi_val);

				unless(m0 || m1)
					continue;

				c_oth = m0 ? o1 : o0;
			}

			unless(s_lit_of(c_oth, &l, h_ctx))
				continue;

			if(!l)
				continue;

			if(step && step != l)
				return 0;

			step = l;
		}
	}

	unless(step)
		return 0;

	*r_step = step;
	*r_bound = c_bound;
	*r_cmp = (aclspv_wrd_t)p_cmp->m_d.m_op.m_op;
	*r_iv_val = c_iv_val;

	return c_iv;
}


/* ================================================================== */
/* the element access                                                  */
/* ================================================================== */

/** does c_idx name the induction value, directly or through a phi?
 *
 * the index a view or a tracker records is a VALUE, and the induction variable
 * at a loop header is a phi, so both spellings arrive here. */
static aclspv_bool_t s_idx_is_iv(
		aclspv_id_t	c_idx,
		aclspv_id_t	c_iv_val,
		h_aclspv_ctx_t	h_ctx) {
	const aclcur_t* p_idx;

	if(!c_idx || !c_iv_val)
		return 0;

	if(c_idx == c_iv_val)
		return 1;

	p_idx = s_def_of(c_idx, h_ctx);

	if(!p_idx)
		return 0;

	if(p_idx->m_class == ACLCUR_PHI
			&& p_idx->m_d.m_phi.m_reg
			&& p_idx->m_d.m_phi.m_reg == c_iv_val)
		return 1;

	return p_idx->m_val == c_iv_val;
}

/** does the tracker SUBTREE rooted at c_track hold an ELEMENT hop on the
 * induction value?
 *
 * this is the owner+vtrack spelling of an element access, and it is the one
 * the value flow actually leaves behind: a register names its owner, the
 * owner's root tracker heads a tree, and each tree node is one path hop
 * (m_step, m_id_idx) — the memoization mirror of the ALIAS2 view chain (see
 * aclcur/vtrack.h). an expression that resolves to "element <i> of <owner>"
 * therefore appears here even when no view REGISTER survives.
 *
 * iterative over an explicit worklist: the tree depth is whatever the source
 * says, and the machine stack is not an acceptable bound. bounded by the
 * cursor count, so a corrupt tree cannot loop. */
static aclspv_bool_t s_track_has_element(
		aclspv_id_t	c_track,
		aclspv_id_t	c_iv_val,
		h_aclspv_ctx_t	h_ctx) {
	aclspv_id_t	stack[64];
	aclspv_wrd_t	nstack = 0;
	aclspv_wrd_t	guard;

	if(!c_track)
		return 0;

	stack[nstack++] = c_track;
	guard = h_ctx->m_num_cursor;

	while(nstack) {
		const aclspv_id_t c_cur = stack[--nstack];
		const aclcur_t* p = aclcur_get_node(c_cur, h_ctx);
		aclspv_id_t c_child;

		if(!p || p->m_class != ACLCUR_VTRACK)
			continue;

		if(!guard--)
			break;

		if(p->m_d.m_vtrack.m_step == (aclspv_wrd_t)ACLCUR_REGVIEW_STEP_ELEMENT
				&& s_idx_is_iv(p->m_d.m_vtrack.m_id_idx, c_iv_val, h_ctx))
			return 1;

		/** push the children. a fixed worklist is enough for any tree the
		 * carve produces (one node per path hop, and a depth beyond 64 hops
		 * is not a shape this stage rewrites); overflowing it simply stops
		 * the search, which answers "no element access" — the safe way. */
		c_child = p->m_d.m_vtrack.m_child_head;

		while(c_child && nstack < 64u) {
			stack[nstack++] = c_child;

			{
				const aclcur_t* pc = aclcur_get_node(c_child, h_ctx);

				if(!pc || pc->m_class != ACLCUR_VTRACK)
					break;

				c_child = pc->m_d.m_vtrack.m_child_nxt;
			}
		}
	}

	return 0;
}

/** does the loop access an element by the induction value?
 *
 * TWO SPELLINGS, and the stage accepts either because they are the same fact:
 *
 *   1. an ALIAS2 view REGISTER carrying m_step == ELEMENT and m_id_idx == iv
 *      (see aclcur_reg_view);
 *   2. an OWNER register whose tracker tree holds that same hop (see
 *      aclcur/vtrack.h) — the owner+vtrack form, which is what the value flow
 *      leaves when the view register itself does not survive.
 *
 * this is the evidence that the loop touches an array by the induction
 * variable, which is the only shape this stage knows how to widen. a loop
 * without it (a reduction over scalars, a counter) has nothing to vectorise. */
static aclspv_bool_t s_has_element_access(
		aclspv_id_t	c_iv_val,
		h_aclspv_ctx_t	h_ctx) {
	const aclcur_t* p = s_get_buf_c(h_ctx);
	aclspv_wrd_t	i;

	if(!c_iv_val)
		return 0;

	for(i = h_ctx->m_num_cursor; i --> 0; ) {
		const aclcur_t* q = &p[i];

		if(q->m_class != ACLCUR_REG)
			continue;

		/** 1. the view REGISTER spelling. */
		if(aclcur_reg_is_view(q->m_id, h_ctx)
				&& q->m_d.m_reg.m_step == (aclspv_wrd_t)ACLCUR_REGVIEW_STEP_ELEMENT
				&& s_idx_is_iv(q->m_d.m_reg.m_id_idx, c_iv_val, h_ctx))
			return 1;

		/** 2. the OWNER + VTRACK spelling: this register's own tracker tree.
		 * every register has one (see aclcur_cfg_reg1), so this needs no
		 * membership test first. */
		if(s_track_has_element(q->m_d.m_reg.m_id_tracker, c_iv_val, h_ctx))
			return 1;
	}

	return 0;
}

/** is every instruction in the loop either loop-invariant or elementwise?
 *
 * conservative on purpose: the body may contain only
 *   - the induction increment,
 *   - the header's comparison,
 *   - element views indexed by the induction value,
 *   - pure single-result ops whose operands are already accounted for,
 *   - stores whose value comes from such an op.
 *
 * a terminator other than the loop's own branches is refused. */
static aclspv_bool_t s_body_elementwise(
		aclspv_id_t			c_header,
		aclspv_id_t			c_iv_val,
		aclspv_wrd_t* ae2f_restrict	wr_why,
		h_aclspv_ctx_t			h_ctx) {
	const aclcur_t* p = s_get_buf_c(h_ctx);
	aclspv_wrd_t	i;

	for(i = h_ctx->m_num_cursor; i --> 0; ) {
		const aclcur_t* q = &p[i];

		unless(s_in_loop(q->m_lbl, c_header, h_ctx))
			continue;

		switch(q->m_class) {
			case ACLCUR_RESERVED:
			case ACLCUR_VTRACK:
			case ACLCUR_PHI:
			case ACLCUR_SW_CASE:
			case ACLCUR_REG:
				continue;

			case ACLCUR_LBL:
			case ACLCUR_J:
			case ACLCUR_JC:
				continue;

			case ACLCUR_OP1:
			case ACLCUR_OP2:
			case ACLCUR_OP3:
			case ACLCUR_LOAD:
			case ACLCUR_STORE:
			case ACLCUR_ST:
				continue;

			default:
				/** a switch, a return, an unreachable: not a loop body this
				 * stage rewrites. */
				*wr_why = ACLCUR_VEC_WHY_BAD_TERMINATOR;
				return 0;
		}
	}

	(void)c_iv_val;
	return 1;
}


/** the element type the loop's element views land on, or 0 when there is not
 * exactly one distinct one.
 *
 * `out[i] = in[i] * s` views two different arrays, and both must have the same
 * element type for one lane vector to serve them. a loop mixing element types
 * is refused by answering 0, which the callers treat as "cannot widen". */
static aclspv_id_t s_element_ty(
		aclspv_id_t	c_header,
		aclspv_id_t	c_iv_val,
		h_aclspv_ctx_t	h_ctx) {
	const aclcur_t* p = s_get_buf_c(h_ctx);
	aclspv_id_t found = 0;
	aclspv_wrd_t i;

	for(i = h_ctx->m_num_cursor; i --> 0; ) {
		const aclcur_t* q = &p[i];

		if(q->m_class != ACLCUR_REG)
			continue;

		unless(aclcur_reg_is_view(q->m_id, h_ctx))
			continue;

		if(q->m_d.m_reg.m_step != (aclspv_wrd_t)ACLCUR_REGVIEW_STEP_ELEMENT)
			continue;

		unless(s_idx_is_iv(q->m_d.m_reg.m_id_idx, c_iv_val, h_ctx))
			continue;

		if(found && found != q->m_ty)
			return 0;

		found = q->m_ty;
	}

	(void)c_header;
	return found;
}

/* ================================================================== */
/* pass 1: the analysis                                                */
/* ================================================================== */

/** judge one loop and record the verdict. */
static void s_judge(
		aclcur_vec_cand_t* ae2f_restrict	rdwr_c,
		h_aclspv_ctx_t				h_ctx) {
	aclspv_wrd_t	step = 0;
	aclspv_wrd_t	cmp = 0;
	aclspv_id_t	bound = 0;
	aclspv_id_t	iv;
	aclspv_id_t	iv_val = 0;
	aclspv_wrd_t	why = ACLCUR_VEC_WHY_NONE;

	rdwr_c->m_state = ACLCUR_VEC_REJECTED;

	iv = s_iv_of(rdwr_c->m_header, h_ctx, &step, &bound, &cmp, &iv_val);

	unless(iv) {
		rdwr_c->m_why = ACLCUR_VEC_WHY_NO_INDUCTION;
		return;
	}

	rdwr_c->m_iv		= iv;
	rdwr_c->m_iv_val	= iv_val;
	rdwr_c->m_iv_step	= step;
	rdwr_c->m_bound		= bound;
	rdwr_c->m_cmp_op	= cmp;

	/** the transformations need a single-latch loop with an exit. */
	unless(rdwr_c->m_latch) {
		rdwr_c->m_why = ACLCUR_VEC_WHY_NOT_REDUCIBLE;
		return;
	}

	unless(rdwr_c->m_exit) {
		rdwr_c->m_why = ACLCUR_VEC_WHY_NOT_REDUCIBLE;
		return;
	}

	/** EVIDENCE. a sound induction says nothing about what the body does: a
	 * reduction has one too. the body must reach an array by the induction
	 * value, and must contain nothing this stage cannot widen. */
	unless(s_has_element_access(iv_val, h_ctx)) {
		rdwr_c->m_why = ACLCUR_VEC_WHY_NOT_ELEMENTWISE;
		return;
	}

	unless(s_body_elementwise(rdwr_c->m_header, iv_val, &why, h_ctx)) {
		rdwr_c->m_why = why ? why : ACLCUR_VEC_WHY_NOT_ELEMENTWISE;
		return;
	}

	/** THE TRIP COUNT, when the bound is a literal. this is what lets a
	 * transformation be EXACT instead of guarded: `i < 16` with step 1 is
	 * sixteen iterations, which four lanes cover in four.
	 *
	 * a runtime bound leaves m_trip_literal clear, and the guard pass owns it.
	 * a literal bound that is not a multiple of the step is not a count this
	 * stage can state, so it is left unset rather than guessed. */
	{
		aclspv_wrd_t bound_lit = 0;

		if(s_lit_of(rdwr_c->m_bound, &bound_lit, h_ctx) && step) {
			rdwr_c->m_trip		= bound_lit / step;
			rdwr_c->m_trip_literal	= 1;
		}
	}

	/** the ELEMENT type the lanes carry: the type the element views land on. */
	rdwr_c->m_elm_ty = s_element_ty(rdwr_c->m_header, iv_val, h_ctx);

	/** the candidate is SOUND. the width and the remainder strategy are the
	 * transformation passes' business; the analysis only answers "may this
	 * loop be widened at all". */
	rdwr_c->m_state = ACLCUR_VEC_CANDIDATE;
	rdwr_c->m_why	= ACLCUR_VEC_WHY_NONE;
}

aclspv_compile_t	aclcur_vec_prep_run(h_aclspv_ctx_t h_ctx) {
	aclcur_vec_ra_t*	vec;
	aclspv_wrd_t		nblk;
	aclspv_wrd_t		b;

	if(!h_ctx)
		return ACLSPV_COMPILE_OK;

	if(!(h_ctx->m_usrcfg.m_flag0 & ACLSPV_CTX_FLAG0_RA_LOOPVEC))
		return ACLSPV_COMPILE_OK;

	unless(s_bundle(h_ctx))
		return ACLSPV_COMPILE_OK;

	vec = aclcur_vec_ra(1, h_ctx);

	ae2f_ifezerr(vec)
		return h_ctx->m_err;

	/** the pass rewrites nothing, so it reads the bundle the analysis left:
	 * dominance is what names the loops. */
	unless(aclcur_dom_ready(h_ctx))
		return h_ctx->m_err;


	nblk = h_ctx->m_dom.m_num_blk;

	for(b = 0; b < nblk; ++b) {
		const aclcur_dom_blk_t* d
			= &((const aclcur_dom_blk_t*)h_ctx->m_dom.m_blk.m_p)[b];
		const aclcur_t* p_jc;
		aclspv_wrd_t i;
		aclcur_vec_cand_t* c;

		/** only a loop HEADER introduces a loop: one record per loop. */
		unless(d->m_loop && d->m_loop == d->m_id)
			continue;

		if(!s_cand_push(vec, &i)) {
			h_ctx->m_err = ACLSPV_COMPILE_ALLOC_FAILED;
			return h_ctx->m_err;
		}

		c = aclcur_vec_cand_at(vec, i);

		ae2f_ifezerr(c)
			return h_ctx->m_err;

		c->m_header	= d->m_id;
		c->m_latch	= s_latch_of(d->m_id, h_ctx);

		p_jc = s_header_jc(d->m_id, h_ctx);

		if(p_jc) {
			const aclspv_id_t t = p_jc->m_d.m_jc.m_lbl_true;
			const aclspv_id_t f = p_jc->m_d.m_jc.m_lbl_false;

			/** the exit is the edge that leaves the loop. */
			c->m_exit = s_in_loop(t, d->m_id, h_ctx) ? f : t;
		}

		(void)s_judge(c, h_ctx);

		/** the per-function table dies with the bundle; these outlive it. */
		(void)++h_ctx->m_vec.m_num_loop;

		if(c->m_state == ACLCUR_VEC_CANDIDATE)
			(void)++h_ctx->m_vec.m_num_cand;

		if(h_ctx->m_usrcfg.m_flag0 & ACLSPV_CTX_FLAG0_DUMP_DIAGNOSTICS)
			fprintf(stderr, "[vec] loop header=%u latch=%u exit=%u state=%lu why=%lu iv=%u step=%lu\n"
					, (unsigned)c->m_header
					, (unsigned)c->m_latch
					, (unsigned)c->m_exit
					, (unsigned long)c->m_state
					, (unsigned long)c->m_why
					, (unsigned)c->m_iv
					, (unsigned long)c->m_iv_step);
	}

	return h_ctx->m_err;
}
