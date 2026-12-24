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
#include "./stage.h"

#include <aclty.h>
#include <aclval.h>
#include <aclctx/id.h>

/** the element-type propagation is a fixpoint over the body's element-wise
 * ops; each round widens at least one op, so the bound is defensive only. */
#define	S_VEC_PROP_MAX		4096u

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

/* ================================================================== */
/* the rewrite                                                         */
/* ================================================================== */

/** the integer type the induction value carries. */
static aclspv_id_t s_idx_ty(aclspv_id_t c_idx, h_aclspv_ctx_t h_ctx) {
	const aclcur_t* p = aclcur_get_node(c_idx, h_ctx);

	if(p && p->m_ty)
		return p->m_ty;

	return ACLSPV_ID_I32;
}

/** may lanes travel through this op? a pure element-wise instruction yields the
 * same result over N lanes as N scalar runs; a comparison yields a mask and is
 * refused. */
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

/** does the node at c_at in the stage define a value of the vector type? */
static aclspv_bool_t s_stage_is_vec_def(
		const aclcur_stage_t*	rd_st,
		aclspv_id_t		c_val,
		aclspv_id_t		c_vec_ty) {
	aclspv_wrd_t at;

	if(!c_val || !c_vec_ty)
		return 0;

	at = aclcur_stage_find(rd_st, c_val);

	if(at == 0xFFFFFFFFu)
		return 0;

	{
		const aclcur_t* q = &((const aclcur_t*)rd_st->m_v.m_p)[at];

		return (aclspv_bool_t)(q->m_val == c_val && q->m_ty == c_vec_ty);
	}
}

/* per-object alias record: one outer chain's storage object and the alias
 * minted for it. the list is a growable vector (aclmem): a loop may touch as
 * many objects as its body names. */
typedef struct s_vec_obj {
	aclcur_idx_t	m_box;
	aclspv_id_t	m_alias;
	aclspv_id_t	m_arr_ty;
	aclspv_id_t	m_ptr_arr;
	aclspv_id_t	m_ptr_vec;
} s_vec_obj_t;

/** the alias record for c_box, minting it on first use. returns 0 on failure
 * (allocation or an object that cannot be aliased). */
static s_vec_obj_t* s_obj_get(
		x_aclspv_vec* ae2f_restrict	rdwr_obj,
		aclspv_wrd_t* ae2f_restrict	wr_nobj,
		aclcur_idx_t			c_box,
		aclspv_id_t			c_vec_ty,
		aclspv_wrd_t			c_width,
		aclspv_id_t			c_elm_ty,
		aclspv_wrd_t			c_storage,
		h_aclspv_ctx_t			h_ctx) {
	aclspv_wrd_t i;
	aclspv_id_t c_alias;
	aclspv_id_t c_arr = 0;
	s_vec_obj_t* p = (s_vec_obj_t*)rdwr_obj->m_p;

	for(i = 0; i < *wr_nobj; ++i)
		if(p[i].m_box == c_box)
			return &p[i];

	c_alias = aclcur_vec_alias_mint(c_box, c_vec_ty, c_width, c_elm_ty
			, &c_arr, h_ctx);

	unless(c_alias)
		return 0;

	if(s_aclmem_cgrow2(rdwr_obj, *wr_nobj + 1u, sizeof(s_vec_obj_t)
				, ACLSPV_COMPILE_ALLOC_FAILED))
		return 0;

	p = (s_vec_obj_t*)rdwr_obj->m_p;
	aclmemzero(&p[*wr_nobj], (aclspv_wrd_t)sizeof(s_vec_obj_t));

	p[*wr_nobj].m_box	= c_box;
	p[*wr_nobj].m_alias	= c_alias;
	p[*wr_nobj].m_arr_ty	= c_arr;

	if(c_arr) {
		p[*wr_nobj].m_ptr_arr = aclty_mk_ptr(
				c_arr
				, (enum SpvStorageClass_)c_storage
				, h_ctx);
	}

	p[*wr_nobj].m_ptr_vec = aclty_mk_ptr(
			c_vec_ty
			, (enum SpvStorageClass_)c_storage
			, h_ctx);

	(void)++*wr_nobj;
	return &p[*wr_nobj - 1u];
}

/** widen ONE element access region of the staged buffer: the chains that index
 * c->m_iv_val, and everything computed from them, become vectors.
 *
 * the staged buffer holds the loop body's nodes in [c_lo, c_hi) — the block
 * that owns the chains. only nodes inside that range are touched; a caller
 * that staged a clone of the body passes the clone's range, so the original
 * scalar body (elsewhere in the buffer) keeps its scalar types.
 *
 * @return 1 when the region was widened. */
aclspv_bool_t	aclcur_vec_widen_body(
		aclcur_vec_cand_t* ae2f_restrict	rdwr_c,
		aclcur_stage_t* ae2f_restrict		wr_st,
		aclspv_wrd_t				c_lo,
		aclspv_wrd_t				c_hi,
		aclspv_id_t				c_idx_val,
		h_aclspv_ctx_t				h_ctx) {
	aclcur_t*	p;
	aclspv_wrd_t	n;
	x_aclspv_vec	v_idx;
	x_aclspv_vec	v_id;
	aclspv_wrd_t*	chain_idx;
	aclspv_id_t*	chain_id;
	aclspv_wrd_t	nchain = 0;
	aclspv_wrd_t	div_at;
	aclspv_id_t	c_div;
	aclspv_id_t	c_lit;
	x_aclspv_vec	v_obj;
	aclspv_wrd_t	nobj = 0;
	aclspv_wrd_t	i;
	aclspv_wrd_t	body_lo;
	aclspv_wrd_t	body_hi;
	aclspv_bool_t	ok = 0;

	if(!wr_st || !wr_st->m_v.m_p || !rdwr_c)
		return 0;

	n = wr_st->m_n;

	if(c_hi > n || c_lo >= c_hi)
		return 0;

	body_lo = c_lo;
	body_hi = c_hi;

	p = (aclcur_t*)wr_st->m_v.m_p;

	aclmemzero(&v_idx, sizeof(v_idx));
	aclmemzero(&v_id, sizeof(v_id));
	aclmemzero(&v_obj, sizeof(v_obj));
	aclmem_init(&v_idx, h_ctx);
	aclmem_init(&v_id, h_ctx);
	aclmem_init(&v_obj, h_ctx);

	/** the INNER chains: OpAccessChain nodes whose trailing index is the
	 * induction value. gathered into growable vectors: any body size works. */
	for(i = c_lo; i < c_hi; ++i) {
		aclcur_t* q = &p[i];

		if(q->m_class != ACLCUR_OP2)
			continue;

		if(q->m_d.m_op.m_op != SpvOpAccessChain)
			continue;

		if(q->m_d.m_op.m_o[1] != c_idx_val)
			continue;

		if(s_aclmem_cgrow2(&v_idx, nchain + 1u, sizeof(aclspv_wrd_t)
					, ACLSPV_COMPILE_ALLOC_FAILED)
				|| s_aclmem_cgrow2(&v_id, nchain + 1u
					, sizeof(aclspv_id_t)
					, ACLSPV_COMPILE_ALLOC_FAILED))
			goto done;

		p = (aclcur_t*)wr_st->m_v.m_p;
		chain_idx = (aclspv_wrd_t*)v_idx.m_p;
		chain_id = (aclspv_id_t*)v_id.m_p;
		chain_idx[nchain] = i;
		chain_id[nchain] = p[i].m_id;
		++nchain;
	}

	unless(nchain)
		goto done;

	chain_idx = (aclspv_wrd_t*)v_idx.m_p;
	chain_id = (aclspv_id_t*)v_id.m_p;

	c_lit = aclutil_mk_constant_val_id(rdwr_c->m_width, h_ctx);

	ae2f_ifezerr(c_lit)
		goto done;

	/** the divided index `i / N`, inserted right after the block's label and
	 * its phis so it dominates every chain that names it. */
	div_at = c_lo;

	while(div_at < c_hi) {
		const aclcur_t* q = &p[div_at];

		if(q->m_class == ACLCUR_LBL || q->m_class == ACLCUR_PHI)
			(void)++div_at;
		else
			break;
	}

	div_at = aclcur_stage_insert(wr_st, div_at, 1u);

	if(div_at == 0xFFFFFFFFu)
		goto done;

	p = (aclcur_t*)wr_st->m_v.m_p;
	c_div = aclctx_newid(h_ctx);

	unless(c_div)
		goto done;

	{
		aclcur_t* slot = &p[div_at];

		slot->m_class		= ACLCUR_OP2;
		slot->m_id		= c_div;
		slot->m_val		= c_div;
		slot->m_ty		= s_idx_ty(c_idx_val, h_ctx);
		slot->m_flag0		|= aclcur_flag0(ACLCUR_FLAG0_VALUE);
		slot->m_d.m_op.m_op	= SpvOpSDiv;
		slot->m_d.m_op.m_o[0]	= c_idx_val;
		slot->m_d.m_op.m_o[1]	= c_lit;
		slot->m_num_ref		= nchain;

		/* inserted nodes inherit the block label of a neighbour. */
		if(div_at) {
			slot->m_lbl	= p[div_at - 1u].m_lbl;
			slot->m_depth	= p[div_at - 1u].m_depth;
		}

		/* count the node into its block: every block-tail computation is an
		 * offset from the label node. */
		{
			aclspv_wrd_t k;

			for(k = 0; k < wr_st->m_n; ++k) {
				if(p[k].m_class == ACLCUR_LBL
						&& p[k].m_id == slot->m_lbl) {
					++p[k].m_d.m_lbl.m_nop;
					break;
				}
			}
		}
	}

	aclcur_stage_ref(wr_st, c_idx_val);
	aclcur_stage_ref(wr_st, c_lit);

	/** indices at or past div_at shifted by one. */
	for(i = 0; i < nchain; ++i)
		if(chain_idx[i] >= div_at)
			(void)++chain_idx[i];

	/* the div was inserted INSIDE the body block: the block's extent grew by
	 * one. everything below is scoped to that block. */
	if(div_at < body_hi)
		++body_hi;

	c_lo = body_lo;
	c_hi = body_hi;

	p = (aclcur_t*)wr_st->m_v.m_p;

	/** repoint each chain at its OWN object's alias, and retype the chain to
	 * the vector pointer. */
	for(i = 0; i < nchain; ++i) {
		aclcur_t* q = &p[chain_idx[i]];
		aclcur_idx_t c_box;
		s_vec_obj_t* p_obj;
		aclspv_wrd_t c_storage = (aclspv_wrd_t)SpvStorageClassStorageBuffer;

		q->m_d.m_op.m_o[1] = c_div;

		{
			/* the outer chain: the base of the inner chain, when it is
			 * itself an OpAccessChain over the storage object. */
			const aclspv_id_t c_base = q->m_d.m_op.m_o[0];
			const aclspv_wrd_t at_out = aclcur_stage_find(wr_st, c_base);

			if(at_out != 0xFFFFFFFFu) {
				aclcur_t* qo = &p[at_out];

				if(qo->m_class == ACLCUR_OP2
						&& qo->m_d.m_op.m_op == SpvOpAccessChain) {
					const aclspv_id_t c_obj_base = qo->m_d.m_op.m_o[0];

					c_box = aclcur_box_of_addr(c_obj_base, h_ctx);

					unless(c_box == ACLCUR_IDX_INVAL) {
						const aclcur_box_t* p_box
							= aclcur_box_at(c_box, h_ctx);

						if(p_box)
							c_storage = p_box->m_storage_class;
					}
				}
				else
					c_box = aclcur_box_of_addr(c_base, h_ctx);
			}
			else
				c_box = aclcur_box_of_addr(c_base, h_ctx);
		}

		unless(c_box != ACLCUR_IDX_INVAL) {
			warn_puts("[vec] a chain has no storage object; the loop stays scalar");
			goto done;
		}

		p_obj = s_obj_get(&v_obj, &nobj, c_box, rdwr_c->m_vec_ty
				, rdwr_c->m_width, rdwr_c->m_elm_ty, c_storage, h_ctx);

		unless(p_obj)
			goto done;

		/* the inner chain's result is a pointer to the VECTOR element (the
		 * divided index indexes the `vec<N>[]` array). */
		unless(p_obj->m_ptr_vec) {
			warn_puts("[vec] no vector pointer type; the loop stays scalar");
			goto done;
		}

		q->m_ty = p_obj->m_ptr_vec;

		/* the OUTER chain (the same chain's base) now selects the alias's
		 * member 0: its base becomes the alias, its type the alias's array
		 * pointer. */
		{
			const aclspv_wrd_t at_out = aclcur_stage_find(wr_st, q->m_d.m_op.m_o[0]);

			if(at_out != 0xFFFFFFFFu) {
				aclcur_t* qo = &p[at_out];

				if(qo->m_class == ACLCUR_OP2
						&& qo->m_d.m_op.m_op == SpvOpAccessChain) {
					qo->m_d.m_op.m_o[0] = p_obj->m_alias;

					if(p_obj->m_ptr_arr)
						qo->m_ty = p_obj->m_ptr_arr;
				}
			}
		}
	}

	/** widen the views, the memory operations and the element-wise ops inside
	 * the body range. */
	{
		aclspv_wrd_t round;

		/** the view registers whose element index is the induction value.
		 * confined to the body block: a saved scalar clone elsewhere in the
		 * stage indexes the same value but must stay scalar. */
		for(i = body_lo; i < body_hi; ++i) {
			aclcur_t* q = &p[i];

			if(q->m_class != ACLCUR_REG)
				continue;

			/* a view is a register with an ALIAS2 parent link; the field
			 * is read directly so a CLONED view (a fresh id that is not
			 * in the live id map) answers the same as an original. */
			if(!q->m_d.m_reg.m_d.m_ref.m_id)
				continue;

			if(q->m_d.m_reg.m_step
					!= (aclspv_wrd_t)ACLCUR_REGVIEW_STEP_ELEMENT)
				continue;

			unless(s_is_idx(q->m_d.m_reg.m_id_idx, c_idx_val, h_ctx))
				continue;

			q->m_ty = rdwr_c->m_vec_ty;
		}

		for(i = body_lo; i < body_hi; ++i) {
			aclcur_t* q = &p[i];

			if(q->m_class == ACLCUR_LOAD) {
				aclspv_wrd_t k;
				aclspv_bool_t hit = 0;

				for(k = 0; k < nchain; ++k)
					if(chain_id[k] == q->m_d.m_load.m_addr) {
						hit = 1;
						break;
					}

				if(hit)
					q->m_ty = rdwr_c->m_vec_ty;
			}
			else if(q->m_class == ACLCUR_STORE) {
				aclspv_wrd_t k;
				aclspv_bool_t hit = 0;

				for(k = 0; k < nchain; ++k)
					if(chain_id[k] == q->m_d.m_store.m_addr) {
						hit = 1;
						break;
					}

				if(hit)
					q->m_ty = rdwr_c->m_vec_ty;
			}
		}

		for(round = 0; round < S_VEC_PROP_MAX; ++round) {
			aclspv_bool_t moved = 0;

			for(i = body_lo; i < body_hi; ++i) {
				aclcur_t* q = &p[i];
				aclspv_wrd_t k;
				aclspv_bool_t c_hit = 0;

				if(q->m_class != ACLCUR_OP2 && q->m_class != ACLCUR_OP1
						&& q->m_class != ACLCUR_OP3)
					continue;

				if(q->m_ty == rdwr_c->m_vec_ty)
					continue;

				unless(s_op_is_lane_wise((aclspv_wrd_t)q->m_d.m_op.m_op))
					continue;

				{
					aclspv_wrd_t c_num_vec = 0;
					aclspv_wrd_t c_num_sca = 0;

					for(k = 0; k < 3; ++k) {
						const aclspv_id_t c_o = q->m_d.m_op.m_o[k];

						if(!c_o)
							continue;

						if(s_stage_is_vec_def(wr_st, c_o, rdwr_c->m_vec_ty))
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
							goto done;

						{
							const aclspv_id_t c_a = q->m_d.m_op.m_o[0];
							const aclspv_id_t c_b = q->m_d.m_op.m_o[1];

							if(s_stage_is_vec_def(wr_st, c_a
										, rdwr_c->m_vec_ty))
								;
							else if(s_stage_is_vec_def(wr_st, c_b
										, rdwr_c->m_vec_ty)) {
								q->m_d.m_op.m_o[0] = c_b;
								q->m_d.m_op.m_o[1] = c_a;
							}
							else
								goto done;
						}

						q->m_d.m_op.m_op = (enum SpvOp_)c_vec_sca;
						c_hit = 1;
					}
					else if(c_num_vec)
						goto done;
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

	ok = 1;

done:
	aclmem_fini(&v_idx);
	aclmem_fini(&v_id);
	aclmem_fini(&v_obj);
	return ok;
}

/** widen one candidate in place: the split fast path. @return 1 when the loop
 * was rewritten. */
static aclspv_bool_t s_split_one(
		aclcur_vec_cand_t* ae2f_restrict	rdwr_c,
		h_aclspv_ctx_t				h_ctx) {
	aclcur_stage_t	st;
	aclcur_t*	p;
	aclspv_wrd_t	lo;
	aclspv_wrd_t	hi;
	aclspv_wrd_t	i;
	aclspv_bool_t	ok;

	if(aclcur_stage_open(&st, h_ctx))
		return 0;

	p = (aclcur_t*)st.m_v.m_p;

	/** the block that owns the first chain: [lo, hi) is its extent. */
	lo = 0;

	for(i = 0; i < st.m_n; ++i) {
		if(p[i].m_class != ACLCUR_OP2)
			continue;

		if(p[i].m_d.m_op.m_op != SpvOpAccessChain)
			continue;

		if(p[i].m_d.m_op.m_o[1] != rdwr_c->m_iv_val)
			continue;

		/* scan back to the block label. */
		{
			aclspv_wrd_t k = i;

			for(;;) {
				if(p[k].m_class == ACLCUR_LBL)
					break;
				if(k == 0)
					break;
				--k;
			}

			lo = k;
		}

		break;
	}

	unless(lo < st.m_n && p[lo].m_class == ACLCUR_LBL) {
		aclcur_stage_fini(&st);
		return 0;
	}

	hi = lo + p[lo].m_d.m_lbl.m_nop;

	if(hi > st.m_n)
		hi = st.m_n;

	ok = aclcur_vec_widen_body(rdwr_c, &st, lo, hi, rdwr_c->m_iv_val, h_ctx);

	if(ok) {
		if(aclcur_stage_publish(&st, h_ctx))
			ok = 0;
	}

	aclcur_stage_fini(&st);

	if(ok)
		rdwr_c->m_trip /= rdwr_c->m_width;

	return ok;
}

aclspv_compile_t	aclcur_vec_split_run(h_aclspv_ctx_t h_ctx) {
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
