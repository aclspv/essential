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

/** @file aclcur/ra/guard.c
 * loop vectorisation: the runtime divisibility guard (pass 3).
 *
 * see ./loopvec_i.h for the stage layout and the candidate record.
 *
 * THE GUARDED LOOP. pass 2 owns the loop whose trip count is a LITERAL multiple
 * of the width. every other sound candidate — a runtime bound, or a literal
 * bound the width does not divide — is this pass's. the loop becomes a VECTOR
 * loop whose header condition carries the runtime guard:
 *
 *     header:
 *         %iv    = OpPhi (init, preheader ; %ivn, latch)
 *         %cond  = iv < bound
 *         %rem   = iv % N
 *         %al    = rem == 0
 *         %next  = iv + N
 *         %room  = next <= bound
 *         %vcond = cond && al && room
 *         OpLoopMerge %exit %latch None
 *         OpBranchConditional %vcond %body %exit
 *     body:   (the widened body: vec<N> load / element-wise ops / store)
 *         OpBranch %latch
 *     latch:
 *         %ivn   = iv + N
 *         OpBranch %header
 *
 * ONE vector iteration replaces N scalar ones. when the guard fails — the
 * remaining trip is below the width, or the index is not aligned — the loop
 * EXITS, with `%iv` (the header phi) naming the first index not covered.
 *
 * THAT IS WHAT PASS 4 PICKS UP. the scalar body is saved as a detached clone
 * of the body block (fresh ids, never referenced until pass 4 hooks it up),
 * and ./epilogue.c builds the scalar remainder loop from it at the exit.
 * until then the clone is an unreferenced block the emit pass powers off, so
 * this pass alone leaves a valid (vector-only) module.
 *
 * THE LOOP SHAPE THIS PASS TAKES. the canonical counted loop ./loopvec.c's
 * analysis judges: a single-block body that branches to a latch that adds one
 * to the induction value and branches back. anything else (a multi-block body,
 * a nested loop) is left as it is — the safe degradation.
 * */

#include "./loopvec_i.h"
#include "./vecsurg.h"

#include <stdio.h>

/** the induction value's semantic type, or I32 when it has none. */
static aclspv_id_t s_iv_ty(aclspv_id_t c_iv_val, h_aclspv_ctx_t h_ctx) {
	const aclcur_t* p = aclcur_get_node(c_iv_val, h_ctx);

	return (p && p->m_ty) ? p->m_ty : (aclspv_id_t)ACLSPV_ID_I32;
}

/** the stage index of the header's terminator JC. */
static aclspv_wrd_t s_header_jc_at(const aclcur_stage_t* rd_st, aclspv_id_t c_header) {
	const aclspv_wrd_t h = aclcur_vs_lbl_at(rd_st, c_header);
	const aclspv_wrd_t end = aclcur_vs_blk_end(rd_st, h);

	if(h == 0xFFFFFFFFu || end <= h + 1u)
		return 0xFFFFFFFFu;

	return end - 1u;
}

/** the stage index of the latch's induction IAdd, or 0xFFFFFFFF. */
static aclspv_wrd_t s_latch_add_at(
		const aclcur_stage_t*	rd_st,
		aclspv_id_t		c_latch,
		aclspv_id_t		c_iv_val) {
	const aclspv_wrd_t l = aclcur_vs_lbl_at(rd_st, c_latch);
	const aclspv_wrd_t end = aclcur_vs_blk_end(rd_st, l);
	const aclcur_t* p = (const aclcur_t*)rd_st->m_v.m_p;
	aclspv_wrd_t i;

	if(l == 0xFFFFFFFFu)
		return 0xFFFFFFFFu;

	for(i = l + 1u; i < end; ++i) {
		if(p[i].m_class == ACLCUR_OP2
				&& p[i].m_d.m_op.m_op == SpvOpIAdd
				&& (p[i].m_d.m_op.m_o[0] == c_iv_val
					|| p[i].m_d.m_op.m_o[1] == c_iv_val))
			return i;
	}

	return 0xFFFFFFFFu;
}

/** rewrite one candidate's loop under the runtime guard.
 * @return 1 on success. */
static aclspv_bool_t s_guard_one(
		aclcur_vec_cand_t* ae2f_restrict	rdwr_c,
		aclspv_wrd_t				c_width,
		aclspv_id_t				c_vec_ty,
		h_aclspv_ctx_t				h_ctx) {
	aclcur_stage_t	st;
	aclcur_vs_shape_t sh;
	aclcur_t*	p;
	aclspv_wrd_t	jc_at;
	aclspv_wrd_t	add_at;
	aclspv_wrd_t	clone_at;
	aclspv_id_t	c_sb;
	aclspv_id_t	c_litN;
	aclspv_id_t	c_lit0;
	aclspv_id_t	c_rem, c_al, c_next, c_room, c_t1, c_vcond;
	aclspv_id_t	c_cond;
	aclspv_id_t	c_ty_int;
	aclspv_bool_t	ok = 0;

	if(aclcur_stage_open(&st, h_ctx))
		return 0;

	unless(aclcur_vs_shape_of(rdwr_c, &st, &sh, h_ctx)) {
		aclcur_stage_fini(&st);
		return 0;
	}

	/* the exit block may be the function's fall-off return (no explicit
	 * terminator in the buffer): once the epilogue follows it, it needs
	 * one. give it one now so the epilogue pass sees a closed block. */
	unless(aclcur_vs_close_exit(&st, sh.m_exit, h_ctx)) {
		aclcur_stage_fini(&st);
		return 0;
	}

	c_litN = aclutil_mk_constant_val_id(c_width, h_ctx);
	c_lit0 = aclutil_mk_constant_val_id(0, h_ctx);

	ae2f_ifezerr(c_litN)
		goto done;

	ae2f_ifezerr(c_lit0)
		goto done;

	c_ty_int = s_iv_ty(rdwr_c->m_iv_val, h_ctx);

	c_sb	= aclctx_newid(h_ctx);
	c_rem	= aclctx_newid(h_ctx);
	c_al	= aclctx_newid(h_ctx);
	c_next	= aclctx_newid(h_ctx);
	c_room	= aclctx_newid(h_ctx);
	c_t1	= aclctx_newid(h_ctx);
	c_vcond	= aclctx_newid(h_ctx);

	if(!c_sb || !c_rem || !c_al || !c_next || !c_room || !c_t1 || !c_vcond)
		goto done;

	/* ---- save the SCALAR body at the buffer tail for pass 4 ---- */
	clone_at = aclcur_vs_clone_block(&st, sh.m_body_lo, sh.m_body_hi
			, 0, 0, c_sb, h_ctx);

	if(clone_at == 0xFFFFFFFFu)
		goto done;

	/* ---- widen the original body in place ---- */
	unless(aclcur_vec_widen_body(rdwr_c, &st, sh.m_body_lo, sh.m_body_hi
				, rdwr_c->m_iv_val, h_ctx))
		goto done;

	/* the body's block extent grew by the divided index (the widen inserted
	 * it inside the body block); the header and latch sit on either side of
	 * the body, and every index used below is found by id, not kept across
	 * the insert. */

	/* ---- the guard ops, inserted right before the header's JC ---- */
	jc_at = s_header_jc_at(&st, sh.m_header);

	if(jc_at == 0xFFFFFFFFu || jc_at + 6u > st.m_n)
		goto done;

	{
		aclspv_wrd_t at = aclcur_stage_insert(&st, jc_at, 6u);

		if(at == 0xFFFFFFFFu)
			goto done;

		jc_at = at + 6u;
	}

	p = (aclcur_t*)st.m_v.m_p;
	c_cond = p[jc_at].m_d.m_jc.m_cond;

	/* the inserted ops belong to the header block. */
	{
		aclspv_wrd_t k;

		for(k = 0; k < 6u; ++k) {
			p[jc_at - 6u + k].m_lbl = sh.m_header;
			aclcur_vs_count_member(&st, sh.m_header);
		}
	}

	p = (aclcur_t*)st.m_v.m_p;

	/* %rem = iv % N */
	aclcur_vs_op2_init(&p[jc_at - 6u], c_rem, sh.m_header, c_ty_int
			, (aclspv_wrd_t)SpvOpSMod, rdwr_c->m_iv_val, c_litN);
	aclcur_stage_ref(&st, rdwr_c->m_iv_val);
	aclcur_stage_ref(&st, c_litN);

	p = (aclcur_t*)st.m_v.m_p;
	/* %al = rem == 0 */
	aclcur_vs_op2_init(&p[jc_at - 5u], c_al, sh.m_header
			, (aclspv_id_t)ACLSPV_ID_BOOL
			, (aclspv_wrd_t)SpvOpIEqual, c_rem, c_lit0);
	aclcur_stage_ref(&st, c_rem);
	aclcur_stage_ref(&st, c_lit0);

	p = (aclcur_t*)st.m_v.m_p;
	/* %next = iv + N */
	aclcur_vs_op2_init(&p[jc_at - 4u], c_next, sh.m_header, c_ty_int
			, (aclspv_wrd_t)SpvOpIAdd, rdwr_c->m_iv_val, c_litN);
	aclcur_stage_ref(&st, rdwr_c->m_iv_val);
	aclcur_stage_ref(&st, c_litN);

	p = (aclcur_t*)st.m_v.m_p;
	/* %room = next <= bound */
	aclcur_vs_op2_init(&p[jc_at - 3u], c_room, sh.m_header
			, (aclspv_id_t)ACLSPV_ID_BOOL
			, (aclspv_wrd_t)SpvOpSLessThanEqual
			, c_next, rdwr_c->m_bound);
	aclcur_stage_ref(&st, c_next);
	aclcur_stage_ref(&st, rdwr_c->m_bound);

	p = (aclcur_t*)st.m_v.m_p;
	/* %t1 = cond && al */
	aclcur_vs_op2_init(&p[jc_at - 2u], c_t1, sh.m_header
			, (aclspv_id_t)ACLSPV_ID_BOOL
			, (aclspv_wrd_t)SpvOpLogicalAnd, c_cond, c_al);
	aclcur_stage_ref(&st, c_cond);
	aclcur_stage_ref(&st, c_al);

	p = (aclcur_t*)st.m_v.m_p;
	/* %vcond = t1 && room */
	aclcur_vs_op2_init(&p[jc_at - 1u], c_vcond, sh.m_header
			, (aclspv_id_t)ACLSPV_ID_BOOL
			, (aclspv_wrd_t)SpvOpLogicalAnd, c_t1, c_room);
	aclcur_stage_ref(&st, c_t1);
	aclcur_stage_ref(&st, c_room);

	p = (aclcur_t*)st.m_v.m_p;
	p[jc_at].m_d.m_jc.m_cond = c_vcond;

	/* ---- the latch steps by N instead of 1 ---- */
	add_at = s_latch_add_at(&st, sh.m_latch, rdwr_c->m_iv_val);

	if(add_at == 0xFFFFFFFFu)
		goto done;

	p = (aclcur_t*)st.m_v.m_p;
	{
		aclspv_id_t* po = p[add_at].m_d.m_op.m_o;
		aclspv_wrd_t k;

		for(k = 0; k < 2u; ++k) {
			if(po[k] == sh.m_step)
				po[k] = c_litN;
		}

		aclcur_stage_ref(&st, c_litN);
	}

	/* the candidate's hand-off to pass 4 */
	rdwr_c->m_epi_body	= c_sb;
	rdwr_c->m_guarded	= 1;
	rdwr_c->m_vec_ty	= c_vec_ty;
	rdwr_c->m_width		= c_width;

	ok = !aclcur_stage_publish(&st, h_ctx);

done:
	aclcur_stage_fini(&st);
	return ok;
}

aclspv_compile_t	aclcur_vec_guard_run(h_aclspv_ctx_t h_ctx) {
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
		aclspv_wrd_t width;
		aclspv_id_t vec_ty;


		ae2f_ifezerr(c)
			return h_ctx->m_err;

		unless(c->m_state == ACLCUR_VEC_CANDIDATE)
			continue;

		/* unit step only: the guard's room test assumes iv + N covers N
		 * elements starting at iv. */
		unless(c->m_iv_step == 1u)
			continue;

		unless(c->m_elm_ty)
			continue;

		width = aclcur_vec_width(c->m_elm_ty, h_ctx);

		if(!width)
			continue;

		/* a statically divisible literal trip count is pass 2's; the guard
		 * owns what pass 2 could not take. */
		if(c->m_trip_literal && c->m_trip && !(c->m_trip % width))
			continue;

		vec_ty = aclty_mk_vec(c->m_elm_ty, width, h_ctx);

		unless(vec_ty)
			continue;

		c->m_width	= width;
		c->m_vec_ty	= vec_ty;

		unless(s_guard_one(c, width, vec_ty, h_ctx))
			continue;

		c->m_state = ACLCUR_VEC_REWRITTEN;
		(void)++vec->m_num_guard;
		(void)++h_ctx->m_vec.m_num_guard;

		if(h_ctx->m_usrcfg.m_flag0 & ACLSPV_CTX_FLAG0_DUMP_DIAGNOSTICS)
			fprintf(stderr, "[vec-guard] loop header=%u widened to %lu lanes\n"
					, (unsigned)c->m_header
					, (unsigned long)width);
	}

	return h_ctx->m_err;
}
