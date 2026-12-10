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

ae2f_ccpure aclspv_id_t aclcur_opdedup_find(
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

	for(i = h_ctx->m_opdedup_num; i --> 0; ) {
		if(rec[i].m_cls != c_cls || rec[i].m_op != (aclspv_wrd_t)c_op) continue;
		if(rec[i].m_ty != c_ty) continue;
		if(rec[i].m_o0 != c_o0 || rec[i].m_o1 != c_o1 || rec[i].m_o2 != c_o2) continue;
		return rec[i].m_id;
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
	(void)++h_ctx->m_opdedup_num;
	return 1;
}

void aclcur_opdedup_reset(h_aclspv_ctx_t h_ctx) {
	h_ctx->m_opdedup_num = 0;
}
