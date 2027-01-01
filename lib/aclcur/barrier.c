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

#include "./op/none.h"
#include "./op.h"

#include "./class.h"
#include "./common.h"
#include "./util.h"
#include "./load/get.h"

#include <aclval.h>
#include <acldiag/loc.h>

#include <ae2f/cc/tail.h>

/** build one result-less OPX node over already-resolved operand ids.
 *
 * the node is an ACLCUR_OPX with a zero type and a zero value — i.e. not a
 * value — so EMIT_aclcur_opx skips the type / result words and the node needs
 * neither a new id nor a value.
 *
 * `c_is_val` (NULL: none) marks the operands that are VALUEs whose producing
 * instruction must survive: a named barrier is one, its initialisation must
 * survive its wait, and the mesh emit's group counts are values too. the other
 * operands are constants / variables, emitted from elsewhere regardless of
 * references.
 *
 * @return the new node id, or 0 on failure.
 * */
static aclcur_id_t s_cfg_none(
		enum SpvOp_			c_op,
		const aclspv_id_t		c_ids[],
		aclspv_wrd_t			c_num,
		const unsigned char*		c_is_val,
		h_aclspv_ctx_t			h_ctx
		) {
	aclspv_id_t		node;
	h_aclcur_t		p_node;
	aclspv_id_t		mbr_prv = 0;
	aclspv_wrd_t		i;

	ae2f_ifezerr(node = aclcur_cfg_node(0, h_ctx))
		return 0;

	ae2f_ifezerr(p_node = aclcur_get_node(node, h_ctx))
		return 0;

	p_node->m_class			= ACLCUR_OPX;
	p_node->m_val			= 0;
	p_node->m_ty			= 0;
	p_node->m_d.m_opx.m_op		= c_op;
	p_node->m_d.m_opx.m_num		= c_num;
	p_node->m_d.m_opx.m_o_head	= 0;
	p_node->m_d.m_opx.m_set		= 0;
	p_node->m_d.m_opx.m_inst	= 0;

	for(i = 0; i < c_num; ++i) {
		aclspv_id_t	mbr;
		h_aclcur_t	p_mbr;
		h_aclcur_t	p_prv;

		/** an operand-link node is never emitted: it is bookkeeping only. */
		ae2f_ifezerr(mbr = aclcur_cfg_node2(0, h_ctx, 1)) {
			/** undo the half-built node: it must not look like a barrier. */
			ae2f_ifezerr(p_node = aclcur_get_node(node, h_ctx)) return 0;
			p_node->m_d.m_opx.m_num = 0;
			return 0;
		}

		/** the cursor buffer may have moved: resolve both ends again. */
		ae2f_ifezerr(p_node = aclcur_get_node(node, h_ctx)) return 0;
		ae2f_ifezerr(p_mbr = aclcur_get_node(mbr, h_ctx)) return 0;

		p_mbr->m_class			= ACLCUR_OPX_MBR;
		p_mbr->m_d.m_opx_mbr.m_operand	= c_ids[i];
		p_mbr->m_d.m_opx_mbr.m_nxt	= 0;

		if(!i) {
			p_node->m_d.m_opx.m_o_head
				= (aclspv_wrd_t)(p_mbr - s_get_buf(h_ctx));
		}
		else {
			ae2f_ifezerr(p_prv = aclcur_get_node(mbr_prv, h_ctx))
				return 0;
			p_prv->m_d.m_opx_mbr.m_nxt
				= (aclspv_wrd_t)(p_mbr - s_get_buf(h_ctx));
		}

		mbr_prv = mbr;
	}

	/** reference the VALUE operands LAST: the operand links may have regrown
	 * (realloc'd) the cursor buffer. */
	if(c_is_val) {
		for(i = 0; i < c_num; ++i) {
			h_aclcur_t p_os;

			if(!c_is_val[i])
				continue;

			p_os = aclcur_get_node(c_ids[i], h_ctx);
			if(p_os)
				(void)++p_os->m_num_ref;
		}
	}

	return node;
}

/** SpvOpControlBarrier / SpvOpMemoryBarrier: no Result Type, no Result.
 *
 * the SPLIT forms (`OpControlBarrierArriveEXT` / `OpControlBarrierWaitEXT`)
 * have the same shape — [op|4][execution][memory][semantics] — so they are
 * emitted here too; the caller adds their extension and capability.
 *
 * the words are scope / semantics values but the operands are id operands, so
 * each one is folded into an OpConstant first.
 *
 * reference is unconditional: an unreferenced barrier is still a barrier, and
 * unlike a store these operands are plain constants that carry no effect of
 * their own.
 * */
aclcur_id_t aclcur_cfg_barrier(
		enum SpvOp_		c_op,
		const aclspv_wrd_t	c_words[],
		aclspv_wrd_t		c_num,
		h_aclspv_ctx_t		h_ctx
		) {
	/** a barrier takes at most three scope words. */
	enum { S_MAX_WORD = 4 };

	aclspv_wrd_t		i;
	aclspv_id_t		IDS[S_MAX_WORD];

	if(c_op != SpvOpControlBarrier && c_op != SpvOpMemoryBarrier
			&& c_op != SpvOpControlBarrierArriveEXT
			&& c_op != SpvOpControlBarrierWaitEXT) {
		acldiag_reject(h_ctx, ACLSPV_DIAG_CODE_MET_INVAL
				, "[aclcur::cfg::barrier] only a barrier has no result type"
				, (aclspv_wrd_t)(sizeof(
						"[aclcur::cfg::barrier] only a barrier has no result type") - 1u));
		return 0;
	}

	ae2f_ifnezerr(!c_num || !c_words) {
		err_puts("[aclcur::cfg::barrier] barrier needs its scope words");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_PRM_INVAL_NIL);
		return 0;
	}

	if(c_num > S_MAX_WORD) {
		err_puts("[aclcur::cfg::barrier] too many scope words");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 0;
	}

	/** the operands are constants of the builtin's u32 parameter type. this
	 * runs before the node is allocated: a later instruction of the block must
	 * not end up in front of the barrier. */
	for(i = 0; i < c_num; ++i) {
		ae2f_ifezerr(IDS[i] = aclval_cfg_by_enum(c_words[i], h_ctx, ACLSPV_ID_U32))
			return 0;
	}

	return s_cfg_none(c_op, IDS, c_num, 0, h_ctx);
}

/** SpvOpMemoryNamedBarrier: [op|4][named barrier][memory scope][semantics].
 *
 * unlike the plain barriers, the FIRST operand is a value — the object
 * `aclspv_nbar_init` made — not a scope/semantics constant. the two words are
 * folded into constants as every barrier's are, and the named barrier is
 * referenced so its initialisation survives emission.
 * */
aclcur_id_t aclcur_cfg_nmembar(
		aclcur_vid_t		c_bar,
		aclspv_wrd_t		c_scope_mem,
		aclspv_wrd_t		c_sem,
		h_aclspv_ctx_t		h_ctx
		) {
	aclspv_id_t	IDS[3];

	/** the named barrier operand is a VALUE: it must have a node, and the
	 * walk must not be handed its storage. */
	{
		const aclcur_t B = aclcur_get_load(c_bar, h_ctx);

		ae2f_ifnezerr(!B.m_val) {
			err_puts("[aclcur::cfg::nmembar] the named barrier is not a value");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_PRM_INVAL_NIL);
			return 0;
		}
	}

	ae2f_ifezerr(IDS[1] = aclval_cfg_by_enum(c_scope_mem, h_ctx, ACLSPV_ID_U32))
		return 0;

	ae2f_ifezerr(IDS[2] = aclval_cfg_by_enum(c_sem, h_ctx, ACLSPV_ID_U32))
		return 0;

	IDS[0] = c_bar;

	{
		/** the named barrier is the one VALUE: its initialisation must
		 * survive the wait. */
		static const unsigned char IS_VAL[3] = { 1, 0, 0 };

		return s_cfg_none(SpvOpMemoryNamedBarrier, IDS, 3, IS_VAL, h_ctx);
	}
}

/** SpvOpEmitMeshTasksEXT: [op|4 or 5][group x][group y][group z][payload].
 *
 * the three counts are VALUES; the optional payload is the OpVariable id
 * itself, which the instruction takes as its last operand. the instruction is
 * a TERMINATOR of the task stage, but that is the body emitter's bookkeeping:
 * here it is only the instruction.
 *
 * @return the new node id, or 0 on failure.
 * */
aclcur_id_t aclcur_cfg_emitmesh(
		aclspv_vid_t		c_x,
		aclspv_vid_t		c_y,
		aclspv_vid_t		c_z,
		aclspv_id_t		c_payload_opt,
		h_aclspv_ctx_t		h_ctx
		) {
	aclspv_id_t		IDS[4];
	unsigned char		IS_VAL[4] = { 1, 1, 1, 0 };
	aclspv_wrd_t		num = 3;
	aclspv_wrd_t		i;

	IDS[0] = c_x;
	IDS[1] = c_y;
	IDS[2] = c_z;

	if(c_payload_opt) {
		IDS[3] = c_payload_opt;
		num = 4;
	}

	/** every count is a VALUE: it must resolve, and its producing instruction
	 * must survive. the payload is a variable id, not a value. */
	for(i = 0; i < (aclspv_wrd_t)3; ++i) {
		unless(aclcur_get_load(IDS[i], h_ctx).m_val) {
			err_puts("[aclcur::cfg::emitmesh] a group count is not a value");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
			return 0;
		}
	}

	return s_cfg_none(SpvOpEmitMeshTasksEXT, IDS, num, IS_VAL, h_ctx);
}

/** a result-less instruction with no operands: the any-hit stage's
 * `OpTerminateRayKHR` / `OpIgnoreIntersectionKHR`.
 *
 * @return the new node id, or 0 on failure.
 * */
aclcur_id_t aclcur_cfg_opx_none(
		enum SpvOp_		c_op,
		h_aclspv_ctx_t		h_ctx
		) {
	return s_cfg_none(c_op, 0, 0, 0, h_ctx);
}

aclcur_id_t aclcur_cfg_opx_none_n(
		enum SpvOp_			c_op,
		const aclspv_id_t		c_ids[],
		aclspv_wrd_t			c_num,
		const unsigned char*		c_is_val,
		h_aclspv_ctx_t			h_ctx
		) {
	ae2fcc_tail_f return s_cfg_none(c_op, c_ids, c_num, c_is_val, h_ctx);
}
