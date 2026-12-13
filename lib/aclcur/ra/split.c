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

/** @file aclcur/ra/split.c
 * loop vectorisation: the statically-divisible fast path (pass 2).
 *
 * THE SHAPE the carve leaves, for `for(i=0;i<4;++i) out[i] = in[i] * 2.0f;`:
 *
 *     %58 = OpAccessChain %ptr<SC,float[]>   %arg %zero     object data ptr
 *     %59 = OpAccessChain %ptr<SC,float>      %58  %iv       the element
 *     %60 = OpLoad       %float              %59
 *     %62 = OpFMul       %float              %f2  %60
 *     %67 = OpAccessChain %ptr<SC,float[]>   %arg2 %zero
 *     %68 = OpAccessChain %ptr<SC,float>      %67  %iv
 *           OpStore      %68 %62
 *
 * THE TARGET, after widening to N lanes:
 *
 *     %alias = OpVariable %ptr<SC,{vec<N>[]}>  StorageBuffer   (same set/binding)
 *     %A      = OpAccessChain %ptr<SC,vec<N>[]> %alias %zero
 *     %div    = OpSDiv %int %iv %N
 *     %Aelt   = OpAccessChain %ptr<SC,vec<N>>   %A %div
 *     %load   = OpLoad   %vec<N> %Aelt
 *     %mul    = OpFMul   %vec<N> ...
 *             OpStore  <vec<N> chain> %mul
 *
 * THE FOUR STEPS. each one exists because spirv-val rejected its absence:
 *
 *   1. ALIAS the object (./alias.c). a vec<N> load out of a `T[]` is not
 *      expressible: the array itself must be `vec<N>[]`. under Logical
 *      addressing a pointer cannot be bitcast, so a second variable at the same
 *      set/binding is the only route — and Vulkan allows it outright.
 *   2. SPLICE `i / N` ahead of the first chain that names it (./splice.h), so
 *      its definition dominates every use in the block.
 *   3. REPOINT the OUTER chain (`(arg, 0)`) at the alias, because the alias is a
 *      struct and its data pointer is member 0. the INNER chain keeps its base
 *      (now the alias's data pointer) and takes `i / N`; both chains are
 *      retyped to the vector pointer.
 *   4. WIDEN the views, the memory operations, and the element-wise ops between
 *      them — PROPAGATED, because a store cannot widen while the value it hands
 *      over is still scalar.
 *
 * WHY IT IS EXACT. only a candidate whose trip count is a LITERAL multiple of N
 * is touched, so the loop runs trip/N times with no remainder: no epilogue, no
 * guard. a runtime bound is the guard pass's work.
 *
 * WHAT IS REFUSED. a loop whose object cannot be aliased keeps its SCALAR form —
 * see the `unless(c_alias)` return below. that is the safe degradation the
 * aliasing contract calls for.
 * */

#include "./loopvec_i.h"
#include "./splice.h"

#include <aclty.h>
#include <aclval.h>
#include <aclctx/id.h>

/** at most this many chains may index one induction value, and at most this many
 * propagation rounds. a body larger than either is not one this pass knows. */
#define	S_VEC_CHAIN_MAX		16u
#define	S_VEC_PROP_MAX		64u

/** does value c_val name c_idx, directly or through a phi? */
static aclspv_bool_t s_is_idx(
		aclspv_id_t	c_val,
		aclspv_id_t	c_idx,
		h_aclspv_ctx_t	h_ctx) {
	const aclcur_t* p;

	if(!c_val || !c_idx)
		return 0;

	if(c_val == c_idx)
		return 1;

	p = aclcur_get_node(c_val, h_ctx);

	if(!p)
		return 0;

	if(p->m_class == ACLCUR_PHI
			&& p->m_d.m_phi.m_reg
			&& p->m_d.m_phi.m_reg == c_idx)
		return 1;

	return p->m_val == c_idx;
}

/** collect, in cursor order, the index and id of every OpAccessChain whose
 * trailing operand is c_idx — the INNER chains, one per access. */
static aclspv_wrd_t s_chains_of_idx(
		aclspv_id_t	c_idx,
		aclcur_idx_t* ae2f_restrict	wr_idx,
		aclspv_id_t* ae2f_restrict	wr_id,
		aclspv_wrd_t			c_max,
		h_aclspv_ctx_t			h_ctx) {
	const aclcur_t* p = s_get_buf_c(h_ctx);
	aclspv_wrd_t n = 0;
	aclspv_wrd_t i;

	if(!c_idx)
		return 0;

	for(i = 0; i < h_ctx->m_num_cursor && n < c_max; ++i) {
		const aclcur_t* q = &p[i];

		if(q->m_class != ACLCUR_OP2)
			continue;

		if(q->m_d.m_op.m_op != SpvOpAccessChain)
			continue;

		if(q->m_d.m_op.m_o[1] != c_idx)
			continue;

		wr_idx[n] = i;
		wr_id[n] = q->m_id;
		++n;
	}

	return n;
}

/** the OUTER chain feeding one inner chain: the OpAccessChain that produces the
 * inner chain's base. 0 when the base is not itself a chain (a plain array
 * argument needs no member-0 select). */
static aclspv_id_t s_outer_of(
		aclspv_id_t	c_inner_id,
		h_aclspv_ctx_t	h_ctx) {
	const aclcur_t* p_inner = aclcur_get_node(c_inner_id, h_ctx);
	const aclcur_t* p_out;

	if(!p_inner || p_inner->m_class != ACLCUR_OP2)
		return 0;

	p_out = aclcur_get_node(p_inner->m_d.m_op.m_o[0], h_ctx);

	if(!p_out || p_out->m_class != ACLCUR_OP2)
		return 0;

	if(p_out->m_d.m_op.m_op != SpvOpAccessChain)
		return 0;

	return p_out->m_id;
}

/** is c_id one of the collected chains? */
static aclspv_bool_t s_in_chains(
		aclspv_id_t		c_id,
		const aclspv_id_t*	rd_ids,
		aclspv_wrd_t		c_n) {
	aclspv_wrd_t i;

	if(!c_id)
		return 0;

	for(i = 0; i < c_n; ++i)
		if(rd_ids[i] == c_id)
			return 1;

	return 0;
}

/** the integer type the induction value carries. */
static aclspv_id_t s_idx_ty(aclspv_id_t c_idx, h_aclspv_ctx_t h_ctx) {
	const aclcur_t* p = aclcur_get_node(c_idx, h_ctx);

	if(p && p->m_ty)
		return p->m_ty;

	return ACLSPV_ID_I32;
}

/** may lanes travel through this op? a pure element-wise instruction yields the
 * same result over N lanes as N scalar runs; a comparison yields a mask and is
 * refused, which is a backstop the analysis has already made unnecessary. */
static aclspv_bool_t s_op_is_lane_wise(aclspv_wrd_t c_op) {
	static const aclspv_wrd_t ALLOWED[] = {
		(aclspv_wrd_t)SpvOpFAdd, (aclspv_wrd_t)SpvOpFSub,
		(aclspv_wrd_t)SpvOpFMul, (aclspv_wrd_t)SpvOpFDiv,
		(aclspv_wrd_t)SpvOpIAdd, (aclspv_wrd_t)SpvOpISub,
		(aclspv_wrd_t)SpvOpIMul,
		(aclspv_wrd_t)SpvOpBitwiseAnd, (aclspv_wrd_t)SpvOpBitwiseOr,
		(aclspv_wrd_t)SpvOpBitwiseXor,
		(aclspv_wrd_t)SpvOpFNegate, (aclspv_wrd_t)SpvOpNot
	};
	aclspv_wrd_t i;

	for(i = 0; i < sizeof(ALLOWED) / sizeof(ALLOWED[0]); ++i)
		if(ALLOWED[i] == c_op)
			return 1;

	return 0;
}

/** is operand c_o the widened vector? "literal" means scalar. */
static aclspv_bool_t s_operand_is_vec(
		aclspv_id_t	c_o,
		aclspv_id_t	c_vec_ty,
		h_aclspv_ctx_t	h_ctx,
		aclcur_idx_t	c_div_at,
		aclspv_wrd_t	c_n) {
	aclcur_idx_t at;
	aclcur_t* p_o;

	if(!c_o || !c_vec_ty)
		return 0;

	at = aclcur_idx_of(c_o, h_ctx);

	if(at == ACLCUR_IDX_INVAL)
		return 0;

	if(at >= c_div_at)
		++at;

	if(at >= c_n)
		return 0;

	p_o = ((aclcur_t*)h_ctx->m_cursors_out.m_p) + at;

	return (aclspv_bool_t)(p_o->m_val == c_o && p_o->m_ty == c_vec_ty);
}

/** the VECTOR-TIMES-SCALAR opcode for c_op, or 0 when c_op has none.
 *
 * spir-v defines a scalar-broadcast form for the MULTIPLY only
 * (OpVectorTimesScalar). every other arithmetic op — a divide, a subtract — needs
 * both operands to be the result type, so a scalar mix there is not expressible
 * with a different opcode and the caller must REFUSE the loop rather than emit
 * something spirv-val will reject. */
static aclspv_wrd_t s_vec_times_scalar(aclspv_wrd_t c_op) {
	return (c_op == (aclspv_wrd_t)SpvOpFMul)
		? (aclspv_wrd_t)SpvOpVectorTimesScalar
		: 0;
}

/** the box an element view of this loop projects, or ACLCUR_IDX_INVAL. */
static aclcur_idx_t s_view_box(
		aclspv_id_t	c_iv_val,
		h_aclspv_ctx_t	h_ctx) {
	const aclcur_t* p = s_get_buf_c(h_ctx);
	aclspv_wrd_t i;

	for(i = 0; i < h_ctx->m_num_cursor; ++i) {
		const aclcur_t* q = &p[i];

		if(q->m_class != ACLCUR_REG)
			continue;

		unless(aclcur_reg_is_view(q->m_id, h_ctx))
			continue;

		if(q->m_d.m_reg.m_step != (aclspv_wrd_t)ACLCUR_REGVIEW_STEP_ELEMENT)
			continue;

		unless(s_is_idx(q->m_d.m_reg.m_id_idx, c_iv_val, h_ctx))
			continue;

		return q->m_d.m_reg.m_id_box;
	}

	return ACLCUR_IDX_INVAL;
}

/* ================================================================== */
/* the rewrite                                                         */
/* ================================================================== */

/** widen one candidate. @return 1 when the loop was rewritten. */
static aclspv_bool_t s_split_one(
		aclcur_vec_cand_t* ae2f_restrict	rdwr_c,
		h_aclspv_ctx_t				h_ctx) {
	aclcur_idx_t	chain_idx[S_VEC_CHAIN_MAX];
	aclspv_id_t	chain_id[S_VEC_CHAIN_MAX];
	aclspv_id_t	outer_id[S_VEC_CHAIN_MAX];
	aclspv_wrd_t	nouter = 0;
	aclspv_wrd_t	nchain;
	aclspv_id_t	c_lit;
	aclspv_id_t	c_div;
	aclspv_id_t	c_alias;
	aclspv_id_t	c_ptr_vec;
	aclspv_id_t	c_arr_ty = 0;
	aclcur_idx_t	div_at;
	aclcur_idx_t	c_box;
	aclspv_wrd_t	c_storage;
	aclspv_wrd_t	i;

	nchain = s_chains_of_idx(rdwr_c->m_iv_val, chain_idx, chain_id
			, S_VEC_CHAIN_MAX, h_ctx);

	unless(nchain)
		return 0;

	c_box = s_view_box(rdwr_c->m_iv_val, h_ctx);

	if(c_box == ACLCUR_IDX_INVAL)
		return 0;

	/** STEP 1: the alias. an object with no descriptor to alias keeps its
	 * loop SCALAR — the safe degradation. */
	c_alias = aclcur_vec_alias_mint(
			c_box
			, rdwr_c->m_vec_ty
			, rdwr_c->m_width
			, rdwr_c->m_elm_ty
			, &c_arr_ty
			, h_ctx);

	unless(c_alias) {
		warn_puts("[vec-split] the object has no aliasable descriptor; the "
				"loop stays scalar");
		return 0;
	}

	{
		const aclcur_box_t* p_box = aclcur_box_at(c_box, h_ctx);

		c_storage = p_box
			? p_box->m_storage_class
			: (aclspv_wrd_t)SpvStorageClassStorageBuffer;
	}

	ae2f_ifezerr(c_ptr_vec = aclty_mk_ptr(
				rdwr_c->m_vec_ty
				, (enum SpvStorageClass_)c_storage
				, h_ctx))
		return 0;

	/** the distinct OUTER chains, gathered before anything is staged. */
	for(i = 0; i < nchain; ++i) {
		const aclspv_id_t c_out = s_outer_of(chain_id[i], h_ctx);
		aclspv_wrd_t k;

		if(!c_out)
			continue;

		for(k = 0; k < nouter; ++k)
			if(outer_id[k] == c_out)
				break;

		if(k < nouter)
			continue;

		outer_id[nouter++] = c_out;
	}

	c_lit = aclutil_mk_constant_val_id(rdwr_c->m_width, h_ctx);

	ae2f_ifezerr(c_lit)
		return 0;

	/** STEP 2: splice `i / N` ahead of the first chain that names it. */
	div_at	= chain_idx[0];
	c_div	= aclctx_newid(h_ctx);

	ae2f_ifezerr(c_div)
		return 0;

	if(aclcur_splice_open(div_at, 1u, h_ctx)) {
		h_ctx->m_err = ACLSPV_COMPILE_ALLOC_FAILED;
		return 0;
	}

	{
		aclcur_t* slot = ((aclcur_t*)h_ctx->m_cursors_out.m_p) + div_at;

		/** EMIT_aclcur_op2 asserts the universal value-node convention: the
		 * node's identity IS its result, and it carries ACLCUR_FLAG0_VALUE. */
		slot->m_class		= ACLCUR_OP2;
		slot->m_id		= c_div;
		slot->m_val		= c_div;
		slot->m_ty		= s_idx_ty(rdwr_c->m_iv_val, h_ctx);
		slot->m_flag0		|= aclcur_flag0(ACLCUR_FLAG0_VALUE);
		/** the index is SIGNED (`i` is an `int`) and OpUDiv demands an
		 * unsigned result type; the counter is never negative here. */
		slot->m_d.m_op.m_op	= SpvOpSDiv;
		slot->m_d.m_op.m_o[0]	= rdwr_c->m_iv_val;
		slot->m_d.m_op.m_o[1]	= c_lit;
		/** the chains are its users, so its result must survive the emit
		 * pass's "an unreferenced op is elided" rule. */
		slot->m_num_ref		= nchain;

		{
			h_aclcur_t p_o0 = aclcur_get_node(rdwr_c->m_iv_val, h_ctx);
			h_aclcur_t p_o1 = aclcur_get_node(c_lit, h_ctx);

			if(p_o0)	(void)++p_o0->m_num_ref;
			if(p_o1)	(void)++p_o1->m_num_ref;
		}
	}

	if(aclcur_splice_claim(div_at, c_div, h_ctx))
		return 0;

	/** STEP 3: the OUTER chains now select the alias's member 0, and the INNER
	 * chains index the divided element with the vector pointer type. every
	 * index is the LIVE one shifted past the insertion. */
	for(i = 0; i < nouter; ++i) {
		const aclcur_idx_t at = aclcur_idx_of(outer_id[i], h_ctx);

		aclcur_t* q;

		if(at == ACLCUR_IDX_INVAL)
			return 0;

		q = ((aclcur_t*)h_ctx->m_cursors_out.m_p)
			+ (at >= div_at ? at + 1u : at);

		q->m_d.m_op.m_o[0] = c_alias;

		/** and its RESULT TYPE, which is the pointer to the array: the alias
		 * holds `vec<N>[]`, so member 0's pointer must say so. spirv-val:
		 * "OpAccessChain result type does not match the type that results
		 * from indexing into the base". */
		{
			if(c_arr_ty) {
				aclspv_id_t c_ptr_arr = 0;

				ae2f_ifezerr(c_ptr_arr = aclty_mk_ptr(
							c_arr_ty
							, (enum SpvStorageClass_)c_storage
							, h_ctx))
					return 0;

				q->m_ty = c_ptr_arr;
			}
		}
	}

	for(i = 0; i < nchain; ++i) {
		aclcur_t* q = ((aclcur_t*)h_ctx->m_cursors_out.m_p)
			+ chain_idx[i] + 1u;

		q->m_d.m_op.m_o[1]	= c_div;
		q->m_ty			= c_ptr_vec;
	}

	/** STEP 4: widen the views and the memory operations, then propagate. */
	{
		const aclspv_wrd_t n
			= (aclspv_wrd_t)(h_ctx->m_cursors_out.m_sz / sizeof(aclcur_t));

		for(i = 0; i < n; ++i) {
			aclcur_t* q = ((aclcur_t*)h_ctx->m_cursors_out.m_p) + i;

			if(q->m_class == ACLCUR_REG
					&& aclcur_reg_is_view(q->m_id, h_ctx)
					&& q->m_d.m_reg.m_step
						== (aclspv_wrd_t)ACLCUR_REGVIEW_STEP_ELEMENT
					&& s_is_idx(q->m_d.m_reg.m_id_idx, rdwr_c->m_iv_val, h_ctx)) {
				q->m_ty = rdwr_c->m_vec_ty;
				continue;
			}

			if(q->m_class == ACLCUR_LOAD
					&& s_in_chains(q->m_d.m_load.m_addr, chain_id, nchain))
				q->m_ty = rdwr_c->m_vec_ty;

			if(q->m_class == ACLCUR_STORE
					&& s_in_chains(q->m_d.m_store.m_addr, chain_id, nchain))
				q->m_ty = rdwr_c->m_vec_ty;
		}

		/** propagate: an op consuming a widened value computes over N lanes, so
		 * ITS result is a vector and whatever consumes that follows. */
		{
			aclspv_wrd_t round;

			for(round = 0; round < S_VEC_PROP_MAX; ++round) {
				aclspv_bool_t moved = 0;

				for(i = 0; i < n; ++i) {
					aclcur_t* q = ((aclcur_t*)h_ctx->m_cursors_out.m_p) + i;
					aclspv_wrd_t k;
					aclspv_bool_t c_hit = 0;

					if(q->m_class != ACLCUR_OP2 && q->m_class != ACLCUR_OP1
							&& q->m_class != ACLCUR_OP3)
						continue;

					if(q->m_ty == rdwr_c->m_vec_ty)
						continue;

					unless(s_op_is_lane_wise((aclspv_wrd_t)q->m_d.m_op.m_op))
						continue;

					/** HOW MANY OPERANDS ARE WIDENED. the opcode follows from
					 * that count, because spir-v demands every arithmetic
					 * operand match the result type:
					 *
					 *   N widened, 0 scalar  -> the op is already lane-wise
					 *   N widened, 1 scalar  -> a VECTOR-times-SCALAR opcode,
					 *                           which broadcasts by definition
					 *   otherwise            -> not expressible here: refuse
					 */
					{
						aclspv_wrd_t c_num_vec = 0;
						aclspv_wrd_t c_num_sca = 0;

						for(k = 0; k < 3; ++k) {
							const aclspv_id_t c_o = q->m_d.m_op.m_o[k];
							aclcur_idx_t at;
							aclcur_t* p_o;

							if(!c_o)
								continue;

							at = aclcur_idx_of(c_o, h_ctx);

							if(at == ACLCUR_IDX_INVAL) {
								/** an operand with no node is a literal: a
								 * scalar by definition. */
								(void)++c_num_sca;
								continue;
							}

							if(at >= div_at)
								++at;

							if(at >= n) {
								(void)++c_num_sca;
								continue;
							}

							p_o = ((aclcur_t*)h_ctx->m_cursors_out.m_p) + at;

							if(p_o->m_val == c_o
									&& p_o->m_ty == rdwr_c->m_vec_ty)
								(void)++c_num_vec;
							else
								(void)++c_num_sca;
						}

						if(c_num_vec && !c_num_sca)
							c_hit = 1;
						else if(c_num_vec && c_num_sca == 1u) {
							const aclspv_wrd_t c_vec_sca
								= s_vec_times_scalar(
										(aclspv_wrd_t)q->m_d.m_op.m_op);

							if(!c_vec_sca)
								return 0;

							/** OpVectorTimesScalar is (VECTOR, scalar), and
							 * the carve may have spelled the multiply either
							 * way round. swap so the vector is first. */
							{
								const aclspv_id_t c_a = q->m_d.m_op.m_o[0];
								const aclspv_id_t c_b = q->m_d.m_op.m_o[1];

								if(s_operand_is_vec(c_a, rdwr_c->m_vec_ty,
											h_ctx, div_at, n))
									;
								else if(s_operand_is_vec(c_b, rdwr_c->m_vec_ty,
											h_ctx, div_at, n)) {
									q->m_d.m_op.m_o[0] = c_b;
									q->m_d.m_op.m_o[1] = c_a;
								}
								else
									return 0;
							}

							q->m_d.m_op.m_op = c_vec_sca;
							c_hit = 1;
						}
						else if(c_num_vec)
							/** a three-way mix is not expressible. */
							return 0;
					}

					if(c_hit) {
						q->m_ty = rdwr_c->m_vec_ty;
						moved = 1;
					}
				}

				if(!moved)
					break;
			}
		}
	}

	rdwr_c->m_trip /= rdwr_c->m_width;

	return 1;
}

/** PASS 2 IS PARKED. the rewrite, the splice and the descriptor alias all work
 * — spirv-val walks the module down to ONE defect: the widened multiply has a
 * scalar operand (`OpFMul %vec4 %float_2 %60`), which spir-v forbids because
 * both arithmetic operands must be the result type. the fix is a scalar-operand
 * policy: `OpVectorTimesScalar` when exactly one side is widened, two vectors
 * otherwise, and a refusal for any other mix. that is a design step of its own,
 * so the row is DISABLED in ra_passes[] and this guard keeps the body from
 * acting while it is. remove the guard when the policy lands. */
#define	ACLCUR_VEC_SPLIT_PARKED		0

aclspv_compile_t	aclcur_vec_split_run(h_aclspv_ctx_t h_ctx) {
	aclcur_vec_ra_t* vec;
	aclspv_wrd_t i;

	if(!h_ctx)
		return ACLSPV_COMPILE_OK;

	if(!(h_ctx->m_usrcfg.m_flag0 & ACLSPV_CTX_FLAG0_RA_LOOPVEC))
		return ACLSPV_COMPILE_OK;

#if	ACLCUR_VEC_SPLIT_PARKED
	return ACLSPV_COMPILE_OK;
#endif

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

		unless(c->m_trip_literal && c->m_iv_step == 1u)
			continue;

		unless(c->m_elm_ty)
			continue;

		width = aclcur_vec_width(c->m_elm_ty, h_ctx);

		if(!width || !c->m_trip || (c->m_trip % width))
			continue;

		vec_ty = aclty_mk_vec(c->m_elm_ty, width, h_ctx);

		unless(vec_ty)
			continue;

		c->m_width	= width;
		c->m_vec_ty	= vec_ty;

		unless(s_split_one(c, h_ctx))
			continue;

		c->m_state = ACLCUR_VEC_REWRITTEN;
		(void)++vec->m_num_split;
		(void)++h_ctx->m_vec.m_num_split;
	}

	return h_ctx->m_err;
}
