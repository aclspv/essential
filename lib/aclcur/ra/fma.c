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

#include "./fma.h"
#include "./stage.h"
#include "./ra_i.h"
#include "../class.h"
#include "../common.h"
#include "../idmap.h"
#include "../reg.h"
#include "../util.h"

#include <aclty.h>
#include <aclctx/extension.h>
#include <aclctx/capability.h>
#include <aclctx/err.h>
#include <stdio.h>

/** the FMA: `OpFmaKHR` under `SPV_KHR_fma`, capability `FMAKHR` (6030).
 * SPIR-V has no core FMA — the enumerant is `SpvOpFmaKHR` (4427), and the
 * module must declare the extension and capability, which the pass adds
 * through the ctx helpers before the first merge. */
#define	ACLCUR_FMA_OP_FMA	SpvOpFmaKHR
#define	ACLCUR_FMA_CAP		SpvCapabilityFMAKHR
#define	ACLCUR_FMA_EXT		"SPV_KHR_fma"

/** is the semantic type c_ty a floating-point type? OpFMA takes float
 * operands only; an integer add must never become one. */
static aclspv_bool_t s_fma_is_flt(aclty_id_t c_ty, h_aclspv_ctx_t h_ctx) {
	if(!c_ty)
		return 0;

	return (aclspv_bool_t)aclty_is_sclr_flt(aclty_get_simd_sclr(c_ty, h_ctx));
}

/** the stage index of the multiply feeding node c_prod, or ACLCUR_IDX_INVAL.
 * the multiply must be an OP2 OpFMul in the SAME block as c_add_lbl and must
 * precede c_add_at in the stage. */
static aclspv_wrd_t s_fma_mul_at(
		const aclcur_stage_t*	rd_st,
		aclspv_vid_t		c_prod,
		aclcur_lblid_t		c_add_lbl,
		aclspv_wrd_t		c_add_at) {
	const aclcur_t* p;
	aclspv_wrd_t idx;

	if(!c_prod)
		return ACLCUR_IDX_INVAL;

	idx = aclcur_stage_find(rd_st, c_prod);

	if(idx == ACLCUR_IDX_INVAL || idx >= c_add_at)
		return ACLCUR_IDX_INVAL;

	p = &((const aclcur_t*)rd_st->m_v.m_p)[idx];

	unless(p->m_class == ACLCUR_OP2
			&& p->m_d.m_op.m_op == (enum SpvOp_)SpvOpFMul)
		return ACLCUR_IDX_INVAL;

	unless(p->m_lbl && p->m_lbl == c_add_lbl)
		return ACLCUR_IDX_INVAL;

	return idx;
}

/** does ANY node other than the add at c_add_at read the value c_val? the
 * product may only be consumed by the add it is merged into: a second user
 * needs the multiply to stay. the scan is over the STAGE: a multiply an
 * earlier step already killed is RESERVED there and no longer a user. */
static aclspv_bool_t s_fma_has_other_user(
		const aclcur_stage_t*	rd_st,
		aclspv_vid_t		c_val,
		aclspv_wrd_t		c_add_at,
		h_aclspv_ctx_t		h_ctx) {
	const aclcur_t* p_buf = (const aclcur_t*)rd_st->m_v.m_p;
	aclspv_wrd_t i;

	for(i = rd_st->m_n; i --> 0; ) {
		const aclcur_t* p = &p_buf[i];
		aclspv_wrd_t k;

		if(i == c_add_at)
			continue;

		switch(p->m_class) {
			case ACLCUR_OP1:
			case ACLCUR_OP2:
			case ACLCUR_OP3:
			case ACLCUR_ST:
				for(k = 0; k < 3; ++k)
					if(p->m_d.m_op.m_o[k] == c_val)
						return 1;
				break;

			case ACLCUR_OPX: {
				aclspv_wrd_t idx = p->m_d.m_opx.m_o_head;

				while(idx) {
					const aclcur_t* mbr = aclcur_get_node_idx(idx, h_ctx);

					if(!mbr || mbr->m_class != ACLCUR_OPX_MBR)
						break;

					if(mbr->m_d.m_opx_mbr.m_operand == c_val)
						return 1;

					idx = mbr->m_d.m_opx_mbr.m_nxt;
				}
				break;
			}

			case ACLCUR_LOAD:
				if(p->m_d.m_load.m_addr == c_val)
					return 1;
				break;

			case ACLCUR_STORE:
				/** a non-explicit store into a register that needs no memory
				 * emits NOTHING (see aclcur/reg/var.c's store hook): it is a
				 * value-flow copy, not an observer of the product. any other
				 * store — explicit, or into storage that must exist — is a
				 * real second user. */
				if(p->m_val == c_val) {
					if(p->m_flag0 & aclcur_flag0_store(ACLCUR_FLAG0_STORE_EXPLICIT))
						return 1;
					if(aclcur_reg_needs_memory(p->m_d.m_store.m_reg, h_ctx))
						return 1;
				}
				if(p->m_d.m_store.m_addr == c_val)
					return 1;
				break;

			case ACLCUR_JC:
				if(p->m_d.m_jc.m_cond == c_val)
					return 1;
				break;

			case ACLCUR_SW:
				if(p->m_d.m_sw.m_sel == c_val)
					return 1;
				break;

			case ACLCUR_RET:
				if(p->m_val == c_val)
					return 1;
				break;

			case ACLCUR_PHI:
				if(p->m_d.m_phi.m_val == c_val)
					return 1;
				break;

			case ACLCUR_REG:
				if(p->m_d.m_reg.m_id_idx == c_val)
					return 1;
				break;

			default:
				break;
		}
	}

	return 0;
}

/** merge the add at stage index c_at with the multiply it reads, if sound.
 * @return 1 when a pair was merged. */
static aclspv_bool_t s_fma_one(
		aclcur_stage_t* ae2f_restrict	wr_st,
		aclspv_wrd_t			c_at,
		h_aclspv_ctx_t			h_ctx) {
	aclcur_t* p = (aclcur_t*)wr_st->m_v.m_p;
	aclcur_t* p_add = &p[c_at];
	aclspv_vid_t c_prod;
	aclspv_vid_t c_c;
	aclspv_wrd_t mul_at;
	aclcur_t* p_mul;
	aclspv_vid_t c_a;
	aclspv_vid_t c_b;

	if(p_add->m_class != ACLCUR_OP2)
		return 0;

	if(p_add->m_d.m_op.m_op != (enum SpvOp_)SpvOpFAdd)
		return 0;

	if(p_add->m_flag0 & aclcur_flag0(ACLCUR_FLAG0_EFFECT))
		return 0;

	/** one operand is the product, the other is the addend. */
	c_prod = p_add->m_d.m_op.m_o[0];
	c_c = p_add->m_d.m_op.m_o[1];

	mul_at = s_fma_mul_at(wr_st, c_prod, p_add->m_lbl, c_at);

	if(mul_at == ACLCUR_IDX_INVAL) {
		c_prod = p_add->m_d.m_op.m_o[1];
		c_c = p_add->m_d.m_op.m_o[0];
		mul_at = s_fma_mul_at(wr_st, c_prod, p_add->m_lbl, c_at);
	}

	if(mul_at == ACLCUR_IDX_INVAL)
		return 0;

	p_mul = &p[mul_at];

	if(p_mul->m_flag0 & aclcur_flag0(ACLCUR_FLAG0_EFFECT))
		return 0;

	/** the product must have no other user: the merge drops the multiply. */
	if(s_fma_has_other_user(wr_st, c_prod, c_at, h_ctx))
		return 0;

	/** the arithmetic is floating-point: the product type and the add type
	 * must agree, and that type must be a float type (the FMA's result). */
	unless(p_add->m_ty && p_add->m_ty == p_mul->m_ty)
		return 0;

	unless(s_fma_is_flt(p_add->m_ty, h_ctx))
		return 0;

	/** the addend is type-checked by the graph's own construction. */

	/** the multiply's operands are the FMA's multiplicands. refuse a
	 * degenerate shape (an operand naming the product would self-reference). */
	c_a = p_mul->m_d.m_op.m_o[0];
	c_b = p_mul->m_d.m_op.m_o[1];

	if(!c_a || !c_b || c_a == c_prod || c_b == c_prod)
		return 0;

	/** REWRITE. the add becomes the FMA; the multiply dies (RESERVED), which
	 * frees its two references to c_a and c_b — the FMA takes those over by
	 * reading them, so the counts are unchanged for a and b, and +1 for c. */
	/** the FMA takes three operands, so the node becomes an OP3: the emit
	 * pass dispatches on the class and an OP2 would only carry two. */
	p_add->m_class		= ACLCUR_OP3;
	p_add->m_d.m_op.m_op	= (enum SpvOp_)ACLCUR_FMA_OP_FMA;
	p_add->m_d.m_op.m_o[0]	= c_a;
	p_add->m_d.m_op.m_o[1]	= c_b;
	p_add->m_d.m_op.m_o[2]	= c_c;

	p_mul->m_class		= ACLCUR_RESERVED;
	p_mul->m_num_ref	= 0;

	/** the add already held one reference to the product. that reference
	 * dies with the multiply, but the add now also reads c_c directly (it
	 * previously only named it through the FMA's new third operand), so bump
	 * c_c once. */
	aclcur_stage_ref(wr_st, c_c);

	return 1;
}

aclspv_compile_t	aclcur_ra_fma_run(h_aclspv_ctx_t h_ctx) {
	aclcur_stage_t	st;
	aclspv_wrd_t	i;
	aclspv_wrd_t	n_merged = 0;

	if(!h_ctx)
		return ACLSPV_COMPILE_OK;

	/** flag-gated: with the bit clear the pass does not run. */
	if(!(h_ctx->m_usrcfg.m_flag0 & ACLSPV_CTX_FLAG0_RA_FORCEFMA))
		return ACLSPV_COMPILE_OK;

	/** no bundle means the analysis did not run for this function. */
	if(!h_ctx->m_ra.m_p)
		return ACLSPV_COMPILE_OK;

	if(!h_ctx->m_cursors.m_p || !h_ctx->m_num_cursor)
		return ACLSPV_COMPILE_OK;

	/** the FMA needs the extension and the capability; with the explicit
	 * policies set, a context that did not declare them refuses (0) and the
	 * pass leaves the graph alone. */
	ae2f_ifezerr(aclctx_add_extension_by_flag(h_ctx, ACLCUR_FMA_EXT))
		return h_ctx->m_err;

	ae2f_ifezerr(aclctx_add_capability_by_flag(h_ctx
				, (enum SpvCapability_)ACLCUR_FMA_CAP))
		return h_ctx->m_err;

	if(aclcur_stage_open(&st, h_ctx))
		return h_ctx->m_err;

	/** a scan over the stage. pairs are independent: a later add merged first
	 * does not stop an earlier one being merged, and killing a multiply
	 * removes it from the add's operand scan. reversed: a merge of a LATER
	 * add in the same chain can kill a multiply an earlier add also reads —
	 * but that earlier add then no longer sees the multiply (it is RESERVED),
	 * so the conflict is already resolved as "the multiply was consumed by
	 * one add". */
	for(i = st.m_n; i --> 0; ) {
		if(s_fma_one(&st, i, h_ctx))
			(void)++n_merged;
	}

	if(n_merged) {
		aclspv_bool_t pub = aclcur_stage_publish(&st, h_ctx);

		aclcur_stage_fini(&st);

		if(pub)
			return h_ctx->m_err;
	}
	else {
		aclcur_stage_fini(&st);
	}

	if(h_ctx->m_usrcfg.m_flag0 & ACLSPV_CTX_FLAG0_DUMP_DIAGNOSTICS)
		fprintf(stderr, "[fma] merged %lu fma(s)\n"
				, (unsigned long)n_merged);

	return h_ctx->m_err;
}
