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

#ifndef aclcur_opX_h
#define aclcur_opX_h

#include <acldef.h>
#include <aclty.h>
#include <aclctx/id.h>
#include <aclcur.h>

/** @brief operand-link node for >3-operand (opX) ops. chained via cursor-buffer index, like aclty mbr nodes. */
typedef struct {
	aclspv_vid_t	m_operand;
	/** @brief next link node's cursor-buffer index. 0 = terminator. */
	aclspv_wrd_t	m_nxt;
} aclcur_opx_mbr_t;


/** @brief op with variable operand count. operands form a linked list of aclcur_opx_mbr_t. */
typedef struct {
	enum SpvOp_	m_op;
	/** @brief cursor-buffer index of the first operand-link node. 0 = none. */
	aclspv_wrd_t	m_o_head;
	/** @brief operand count. */
	aclspv_wrd_t	m_num;

	/** @brief for SpvOpExtInst: the imported instruction-set id. */
	aclspv_id_t	m_set;
	/** @brief for SpvOpExtInst: the instruction number inside the set. */
	aclspv_wrd_t	m_inst;
} aclcur_opx_t;

aclcur_vid_t aclcur_cfg_opx(
		aclspv_id_reserved_t	c_newid_opt,
		enum SpvOp_	c_op,
		aclty_id_t	c_ty,
		const aclspv_vid_t	c_os[],
		aclspv_wrd_t	c_num,
		h_aclspv_ctx_t	h_ctx
		);

/** an opX whose operands are NOT all values: `c_num_val` leading ones are
 * value ids and are referenced, the rest are RAW words emitted verbatim — a
 * literal, or an `OpFunction` id an instruction takes as an operand.
 *
 * @see aclcur_cfg_opx, whose operands are all values */
aclcur_vid_t aclcur_cfg_opxr(
		aclspv_id_reserved_t	c_newid_opt,
		enum SpvOp_	c_op,
		aclty_id_t	c_ty,
		const aclspv_vid_t	c_os[],
		aclspv_wrd_t	c_num,
		aclspv_wrd_t	c_num_val,
		h_aclspv_ctx_t	h_ctx
		);

/** an opX whose VALUE operands are named one by one: `c_is_val[i]` says
 * whether operand `i` is a value (referenced, resolved) or a raw word (a
 * literal, or an id such as a function's) emitted verbatim.
 *
 * `OpCooperativeMatrixPerElementOpEXT` is the shape this exists for — a value,
 * a function id, then further values.
 *
 * @see aclcur_cfg_opx, aclcur_cfg_opxr */
aclcur_vid_t aclcur_cfg_opxv(
		aclspv_id_reserved_t	c_newid_opt,
		enum SpvOp_	c_op,
		aclty_id_t	c_ty,
		const aclspv_vid_t	c_os[],
		aclspv_wrd_t	c_num,
		const unsigned char*	c_is_val,
		h_aclspv_ctx_t	h_ctx
		);

/** SpvOpFunctionCall: [type][result][function][args...].
 *
 * c_fn is the callee's OpFunction result id; c_args are value ids already
 * converted to the callee's parameter types. never deduplicated: a call has
 * effects, so two identical calls in different blocks must stay two
 * instructions. */
aclspv_vid_t aclcur_cfg_call(
		aclspv_vid_t		c_fn,
		aclty_id_t		c_ty,
		const aclspv_vid_t	c_args[],
		aclspv_wrd_t		c_num,
		h_aclspv_ctx_t		h_ctx
		);

/** one atomic instruction: like aclcur_cfg_opx, but NEVER deduplicated and
 * always carries ACLCUR_FLAG0_EFFECT. *
 * two atomic accesses to one location are two accesses: folding them into one
 * changes the program (an atomic increment invoked twice must increment
 * twice), so the ordinary opX dedup is wrong here. an atomic result may also
 * be unused while its memory effect is not, which is what EFFECT keeps.
 *
 * every operand is a VALUE id: the pointer value, the scope / memory-
 * semantics constants, then the value operand(s). c_ty is 0 for the
 * result-less form (SpvOpAtomicStore). */
aclspv_vid_t aclcur_cfg_atomic(
		enum SpvOp_	c_op,
		aclty_id_t	c_ty,
		const aclspv_vid_t c_os[],
		aclspv_wrd_t	c_num,
		h_aclspv_ctx_t	h_ctx
		);

/** one group / subgroup instruction: like aclcur_cfg_opxv — the value operands
 * are referenced and resolved, the others emitted verbatim — but NEVER
 * deduplicated and always carrying ACLCUR_FLAG0_EFFECT.
 *
 * `OpGroupNonUniformElect` picks ONE invocation, and the quad forms are
 * convergence control: two equal calls are not one instruction, and neither may
 * be dropped because its result is unused. the reason is the same one an atomic
 * gives — the instruction is not a pure function of its operands.
 *
 * @see aclcur_cfg_opxv for the mixed value / raw operand form. */
aclspv_vid_t aclcur_cfg_group(
		enum SpvOp_	c_op,
		aclty_id_t	c_ty,
		const aclspv_vid_t c_os[],
		aclspv_wrd_t	c_num,
		const unsigned char* c_is_val,
		h_aclspv_ctx_t	h_ctx
		);

/** one image instruction: the same mixed value/raw operand form as a group
 * instruction, never deduplicated and always EFFECT (an image write is an
 * effect, and an image read observes state the function does not own). */
aclspv_vid_t aclcur_cfg_img(
		enum SpvOp_	c_op,
		aclty_id_t	c_ty,
		const aclspv_vid_t c_os[],
		aclspv_wrd_t	c_num,
		const unsigned char* c_is_val,
		h_aclspv_ctx_t	h_ctx
		);

/** SpvOpExtInst: [type][result][set id][instruction][operands...] */aclspv_vid_t aclcur_cfg_extinst(
		aclspv_id_reserved_t	c_newid_opt,
		aclty_id_t		c_ty,
		aclspv_id_t		c_set,
		aclspv_wrd_t		c_inst,
		const aclspv_vid_t	c_os[],
		aclspv_wrd_t		c_num,
		h_aclspv_ctx_t		h_ctx
		);

/** SpvOpVectorShuffle: [type][result][v1][v2][component words...].
 *
 * the components are literal words (indices into the concatenation of v1
 * and v2), not id operands: they are emitted verbatim. */
aclspv_vid_t aclcur_cfg_shuffle(
		aclspv_id_reserved_t	c_newid_opt,
		aclty_id_t		c_ty,
		aclspv_vid_t		c_v1,
		aclspv_vid_t		c_v2,
		const aclspv_wrd_t*	c_comps,
		aclspv_wrd_t		c_num,
		h_aclspv_ctx_t		h_ctx
		);

#include "./opX/emit.h"

#endif

