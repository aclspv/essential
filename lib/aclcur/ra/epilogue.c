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

/** @file aclcur/ra/epilogue.c
 * loop vectorisation: the scalar remainder loop (pass 4).
 *
 * see ./loopvec_i.h for the stage layout and the candidate record.
 *
 * WHAT PASS 3 LEFT. the guarded vector loop exits when the remaining trip is
 * below the width or the index is not aligned; its header phi `%iv` then
 * names the first index the vector loop did NOT cover. the scalar body was
 * saved as a detached clone (./guard.c) under the candidate's `m_epi_body`.
 *
 * WHAT THIS PASS BUILDS. a scalar loop at that exit, run from `%iv` up to the
 * bound one element at a time:
 *
 *     header (vector loop):
 *         ...
 *         OpLoopMerge %exit %vlat None
 *         OpBranchConditional %vcond %vbody %exit     ; exit == epi_header
 *     epi_header:
 *         %eiv = OpPhi (iv, header ; %eivn, epi_latch)
 *         %ec  = eiv < bound
 *         OpLoopMerge %epi_exit %epi_latch None
 *         OpBranchConditional %ec %epi_body %epi_exit
 *     epi_body:   (the saved scalar body, indexing with %eiv)
 *         OpBranch %epi_latch
 *     epi_latch:
 *         %eivn = eiv + 1
 *         OpBranch %epi_header
 *     epi_exit:   (the ORIGINAL exit block's content, now naming %eiv as the
 *                  loop's final induction value)
 *
 * the vector loop's merge target becomes `epi_header`, exactly as a loop's
 * merge block may be the header of the loop that follows it (the SPIR-V
 * structured rules only forbid a merge block declared by two headers; the
 * epilogue header declares `epi_exit`).
 *
 * `epi_exit` keeps the original exit block's nodes (relabelled): a use of the
 * original induction value after the loop is the FINAL value of `%eiv`, which
 * is what the vector-then-scalar pair leaves behind — the same value the
 * scalar loop alone would have left.
 *
 * the saved clone is at the buffer tail (pass 3 appended it there); this pass
 * moves it to sit between `epi_header` and `epi_latch`, the order structured
 * control flow requires.
 * */

#include "./loopvec_i.h"
#include "./vecsurg.h"

#include <stdio.h>

/** replace c_old with c_new in every operand slot of one staged node. */
static void s_subst_operand(aclcur_t* q, aclspv_id_t c_old, aclspv_id_t c_new) {
	aclspv_wrd_t k;

	switch(q->m_class) {
		case ACLCUR_OP1:
		case ACLCUR_OP2:
		case ACLCUR_OP3:
		case ACLCUR_OPX:
			for(k = 0; k < 3u; ++k)
				if(q->m_d.m_op.m_o[k] == c_old)
					q->m_d.m_op.m_o[k] = c_new;
			break;

		case ACLCUR_LOAD:
			if(q->m_d.m_load.m_addr == c_old)
				q->m_d.m_load.m_addr = c_new;
			if(q->m_d.m_load.m_reg == c_old)
				q->m_d.m_load.m_reg = c_new;
			break;

		case ACLCUR_STORE:
			if(q->m_d.m_store.m_addr == c_old)
				q->m_d.m_store.m_addr = c_new;
			if(q->m_d.m_store.m_reg == c_old)
				q->m_d.m_store.m_reg = c_new;
			if(q->m_val == c_old)
				q->m_val = c_new;
			break;

		case ACLCUR_REG:
			if(q->m_d.m_reg.m_id_idx == c_old)
				q->m_d.m_reg.m_id_idx = c_new;
			break;

		case ACLCUR_PHI:
			if(q->m_d.m_phi.m_val == c_old)
				q->m_d.m_phi.m_val = c_new;
			break;

		case ACLCUR_RET:
			if(q->m_val == c_old)
				q->m_val = c_new;
			break;

		case ACLCUR_JC:
			if(q->m_d.m_jc.m_cond == c_old)
				q->m_d.m_jc.m_cond = c_new;
			break;

		default:
			break;
	}
}

/** rewrite one guarded candidate's exit into the scalar remainder loop.
 * @return 1 on success. */
static aclspv_bool_t s_epilogue_one(
		aclcur_vec_cand_t* ae2f_restrict	rdwr_c,
		h_aclspv_ctx_t				h_ctx) {
	aclcur_stage_t	st;
	aclcur_vs_shape_t sh;
	aclcur_t*	p;
	aclspv_wrd_t	jc_at;
	aclspv_wrd_t exit_at;
	aclspv_wrd_t exit_end;
	aclspv_wrd_t sb_at;
	aclspv_wrd_t sb_end;
	aclspv_wrd_t enter_at;
	aclspv_id_t	c_eh, c_el, c_ex, c_eiv, c_eiv2, c_eivn, c_ecmp;
	aclspv_id_t	c_lit1;
	aclspv_id_t	c_ty_int;
	aclspv_wrd_t	old_exit_ref;
	aclspv_wrd_t	k;
	aclspv_bool_t	ok = 0;

	if(aclcur_stage_open(&st, h_ctx))
		return 0;

	unless(aclcur_vs_shape_of(rdwr_c, &st, &sh, h_ctx)) {
		aclcur_stage_fini(&st);
		return 0;
	}

	jc_at = 0xFFFFFFFFu;
	{
		/* the header's terminator JC. */
		const aclspv_wrd_t h = aclcur_vs_lbl_at(&st, sh.c_header);
		const aclspv_wrd_t hind = aclcur_vs_blk_end(&st, h);

		if(h != 0xFFFFFFFFu && hind > h + 1u)
			jc_at = hind - 1u;
	}

	if(jc_at == 0xFFFFFFFFu)
		goto done;

	exit_at = aclcur_vs_lbl_at(&st, sh.c_exit);

	if(exit_at == 0xFFFFFFFFu)
		goto done;

	exit_end = aclcur_vs_blk_end(&st, exit_at);

	sb_at = aclcur_vs_lbl_at(&st, rdwr_c->m_epi_body);

	if(sb_at == 0xFFFFFFFFu)
		goto done;

	sb_end = aclcur_vs_blk_end(&st, sb_at);

	unless(sb_end > sb_at)
		goto done;

	/* the header must be the only block naming the exit as a target: pass 3
	 * left the exit's incoming edges to the header's JC false arm and the
	 * OpLoopMerge's merge operand, both rewritten below. */
	p = (aclcur_t*)st.m_v.m_p;
	{
		const aclspv_wrd_t h = aclcur_vs_lbl_at(&st, sh.c_header);
		const aclspv_wrd_t hind = aclcur_vs_blk_end(&st, h);
		aclspv_wrd_t i;

		for(i = 0; i < st.m_n; ++i) {
			if(i == jc_at || (i >= exit_at && i < exit_end))
				continue;

			if(p[i].m_class == ACLCUR_J && p[i].m_d.m_j.m_lbl == sh.c_exit)
				goto done;

			if(p[i].m_class == ACLCUR_JC
					&& (p[i].m_d.m_jc.m_lbl_true == sh.c_exit
						|| p[i].m_d.m_jc.m_lbl_false == sh.c_exit
						|| p[i].m_d.m_jc.m_merge == sh.c_exit
						|| p[i].m_d.m_jc.m_continue == sh.c_exit))
				goto done;
		}

		(void)hind;
	}

	c_lit1 = aclutil_mk_constant_val_id(1, h_ctx);

	ae2f_ifezerr(c_lit1)
		goto done;

	{
		const aclcur_t* piv = aclcur_get_node(rdwr_c->m_iv_val, h_ctx);

		c_ty_int = (piv && piv->m_ty) ? piv->m_ty : (aclspv_id_t)ACLSPV_ID_I32;
	}

	c_eh	= aclctx_newid(h_ctx);
	c_el	= aclctx_newid(h_ctx);
	c_ex	= aclctx_newid(h_ctx);
	c_eiv	= aclctx_newid(h_ctx);
	c_eiv2	= aclctx_newid(h_ctx);
	c_eivn	= aclctx_newid(h_ctx);
	c_ecmp	= aclctx_newid(h_ctx);

	if(!c_eh || !c_el || !c_ex || !c_eiv || !c_eiv2 || !c_eivn || !c_ecmp)
		goto done;

	p = (aclcur_t*)st.m_v.m_p;
	old_exit_ref = p[exit_at].m_num_ref;

	/* ---- the saved scalar clone becomes the epilogue body ---- */
	/* it runs with `%eiv`: every use of the original induction value inside
	 * it becomes the epilogue phi. */
	sb_at = aclcur_vs_lbl_at(&st, rdwr_c->m_epi_body);
	sb_end = aclcur_vs_blk_end(&st, sb_at);

	for(k = sb_at + 1u; k < sb_end; ++k)
		s_subst_operand(&((aclcur_t*)st.m_v.m_p)[k]
				, rdwr_c->m_iv_val, c_eiv);

	/* the clone's own label: one incoming edge (the epilogue header's true
	 * arm); its terminator branches to the epilogue latch. */
	{
		aclcur_t* pl = &((aclcur_t*)st.m_v.m_p)[sb_at];

		pl->m_num_ref = 1u;

		if(sb_end > sb_at + 1u) {
			aclcur_t* pt = &((aclcur_t*)st.m_v.m_p)[sb_end - 1u];

			if(pt->m_class != ACLCUR_J)
				goto done;

			pt->m_d.m_j.m_lbl = c_el;
		}
	}

	/* ---- the original exit block is relabelled epi_exit ---- */
	{
		aclcur_t* pl = &((aclcur_t*)st.m_v.m_p)[exit_at];

		pl->m_id = c_ex;
		pl->m_lbl = c_ex;
		pl->m_num_ref = 2u;	/* epi_header JC false arm + its merge operand */

		for(k = exit_at + 1u; k < exit_end; ++k) {
			aclcur_t* q = &((aclcur_t*)st.m_v.m_p)[k];

			if(q->m_lbl == sh.c_exit)
				q->m_lbl = c_ex;

			/* post-loop uses of the induction value now read the epilogue
			 * phi: it holds the final index at epi_exit. */
			s_subst_operand(q, rdwr_c->m_iv_val, c_eiv);
		}
	}

	/* ---- the epilogue header and latch, just before epi_exit ---- */
	enter_at = aclcur_stage_insert(&st, exit_at, 5u + 3u);

	if(enter_at == 0xFFFFFFFFu)
		goto done;

	p = (aclcur_t*)st.m_v.m_p;

	/* epi_header: LBL, phi x2, cmp, JC = 5 nodes */
	aclcur_vs_lbl_init(&p[enter_at], c_eh, old_exit_ref + 1u);

	p = (aclcur_t*)st.m_v.m_p;
	aclcur_vs_phi_init(&p[enter_at + 1u], c_eiv, c_eh, c_ty_int
			, rdwr_c->m_iv_val, sh.c_header, c_eiv);
	aclcur_vs_phi_init(&p[enter_at + 2u], c_eiv2, c_eh, c_ty_int
			, c_eivn, c_el, c_eiv);
	p[enter_at + 1u].m_d.m_phi.m_nxt = c_eiv2;
	aclcur_vs_count_member(&st, c_eh);
	aclcur_vs_count_member(&st, c_eh);
	aclcur_stage_ref(&st, rdwr_c->m_iv_val);
	aclcur_stage_ref(&st, c_eivn);

	p = (aclcur_t*)st.m_v.m_p;
	aclcur_vs_op2_init(&p[enter_at + 3u], c_ecmp, c_eh
			, (aclspv_id_t)ACLSPV_ID_BOOL
			, rdwr_c->m_cmp_op, c_eiv, rdwr_c->m_bound);
	aclcur_stage_ref(&st, c_eiv);
	aclcur_stage_ref(&st, rdwr_c->m_bound);
	aclcur_vs_count_member(&st, c_eh);

	p = (aclcur_t*)st.m_v.m_p;
	{
		aclcur_t* q = &p[enter_at + 4u];

		aclmemzero(q, sizeof(*q));
		q->m_class		= ACLCUR_JC;
		q->m_id			= aclctx_newid(h_ctx);
		q->m_lbl		= c_eh;
		q->m_d.m_jc.m_cond	= c_ecmp;
		q->m_d.m_jc.m_lbl_true	= rdwr_c->m_epi_body;
		q->m_d.m_jc.m_lbl_false	= c_ex;
		q->m_d.m_jc.m_merge	= c_ex;
		q->m_d.m_jc.m_continue	= c_el;
	}
	/** the header's JC is one of its members too: the block's extent is
	 * `m_nop`, which every block-tail reader offsets from the label. a
	 * block whose JC is not counted looks unterminated. */
	aclcur_vs_count_member(&st, c_eh);

	/* epi_latch: LBL, eivn = eiv + 1, br epi_header = 3 nodes */
	p = (aclcur_t*)st.m_v.m_p;
	aclcur_vs_lbl_init(&p[enter_at + 5u], c_el, 2u);	/* body J + continue ref */
	aclcur_vs_count_member(&st, c_el);

	p = (aclcur_t*)st.m_v.m_p;
	aclcur_vs_op2_init(&p[enter_at + 6u], c_eivn, c_el, c_ty_int
			, (aclspv_wrd_t)SpvOpIAdd, c_eiv, c_lit1);
	aclcur_stage_ref(&st, c_eiv);
	aclcur_stage_ref(&st, c_lit1);
	aclcur_vs_count_member(&st, c_el);

	p = (aclcur_t*)st.m_v.m_p;
	{
		aclcur_t* q = &p[enter_at + 7u];

		aclmemzero(q, sizeof(*q));
		q->m_class	= ACLCUR_J;
		q->m_id		= aclctx_newid(h_ctx);
		q->m_lbl	= c_el;
		q->m_d.m_j.m_lbl = c_eh;
	}
	aclcur_vs_count_member(&st, c_el);

	/* ---- re-point the vector loop's exit at epi_header ---- */
	{
		/* the JC moved by the insertion at exit_at? no: jc_at < exit_at, so
		 * its index did not change. */
		aclcur_t* pjc = &((aclcur_t*)st.m_v.m_p)[jc_at];

		unless(pjc->m_class == ACLCUR_JC)
			goto done;

		if(pjc->m_d.m_jc.m_lbl_true == sh.c_exit)
			pjc->m_d.m_jc.m_lbl_true = c_eh;
		else if(pjc->m_d.m_jc.m_lbl_false == sh.c_exit)
			pjc->m_d.m_jc.m_lbl_false = c_eh;
		else
			goto done;

		pjc->m_d.m_jc.m_merge = c_eh;
	}

	/* ---- move the epilogue body between epi_header and epi_latch ---- */
	{
		aclspv_wrd_t new_sb_at = aclcur_vs_lbl_at(&st, rdwr_c->m_epi_body);
		aclspv_wrd_t new_sb_end;

		if(new_sb_at == 0xFFFFFFFFu)
			goto done;

		new_sb_end = aclcur_vs_blk_end(&st, new_sb_at);

		unless(aclcur_stage_move(&st, new_sb_at, new_sb_end
					, enter_at + 5u) != 0xFFFFFFFFu)
			goto done;
	}

	/* the moves shifted the epi_latch's own position; it moved right by the
	 * body length. nothing left names it by index. */

	rdwr_c->m_state = ACLCUR_VEC_DONE;
	ok = !aclcur_stage_publish(&st, h_ctx);

done:
	aclcur_stage_fini(&st);
	return ok;
}

aclspv_compile_t	aclcur_vec_epilogue_run(h_aclspv_ctx_t h_ctx) {
	aclcur_vec_ra_t* vec;
	aclspv_wrd_t i;

	if(!h_ctx)
		return ACLSPV_COMPILE_OK;

	if(!(h_ctx->m_usrcfg.m_flag0 & ACLSPV_CTX_FLAG0_RA_LOOPVEC))
		return ACLSPV_COMPILE_OK;

	vec = aclcur_vec_ra(0, h_ctx);

	unless(vec)
		return ACLSPV_COMPILE_OK;

	for(i = 0; i < vec->m_ncand; ++i) {
		aclcur_vec_cand_t* c = aclcur_vec_cand_at(vec, i);

		ae2f_ifezerr(c)
			return h_ctx->m_err;

		/* only a guarded rewrite needs (and hands over) a remainder. */
		unless(c->m_state == ACLCUR_VEC_REWRITTEN && c->m_guarded
				&& c->m_epi_body)
			continue;

		unless(s_epilogue_one(c, h_ctx))
			continue;

		(void)++vec->m_num_epilogue;
		(void)++h_ctx->m_vec.m_num_epilogue;

		if(h_ctx->m_usrcfg.m_flag0 & ACLSPV_CTX_FLAG0_DUMP_DIAGNOSTICS)
			fprintf(stderr, "[vec-epilogue] loop header=%u remainder built\n"
					, (unsigned)c->m_header);
	}

	return h_ctx->m_err;
}
