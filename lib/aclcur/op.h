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

#ifndef	aclcur_op1_h
#define aclcur_op1_h

#include <aclcur.h>
#include <aclctx/id.h>
#include "./lbl/id.h"
#include <aclty.h>

typedef struct {
	enum SpvOp_	m_op;
	aclspv_vid_t	m_o[3];
} aclcur_op_t;

/** one record of the per-block op-dedup scratch: the signature an already-
 * emitted instruction was minted with, and the node id it was assigned.
 * `m_cls` is the cursor class (ACLCUR_OP1/OP2/OP3) so one flat table serves
 * every arity; unused operand lanes are 0. */
typedef struct {
	aclspv_wrd_t	m_cls;
	aclspv_wrd_t	m_op;
	aclty_id_t	m_ty;
	aclspv_vid_t	m_o0;
	aclspv_vid_t	m_o1;
	aclspv_vid_t	m_o2;
	aclcur_id_t	m_id;

	/** the block this op was minted in, and that block's depth along the
	 * targeting-branch chain. together these are the dominance key: the finder
	 * reuses a record only when its block dominates the currently open one.
	 * see aclcur_opdedup.c. */
	aclcur_lblid_t	m_lbl;
	aclspv_wrd_t	m_lbl_depth;

	/** the NEXT record with the same signature, newest-first from the bucket
	 * head; ACLCUR_OPDEDUP_NIL ends the chain.
	 *
	 * WHY. the finder used to scan EVERY record, which is O(n) per op and so
	 * O(n^2) for one long body: a 5000-statement shader function added 8550
	 * records and each lookup walked them all, which cost minutes. the
	 * signature cannot be a plain hash key, though — the finder must return
	 * the newest record of the signature whose block DOMINATES the use, so it
	 * may have to skip several with that signature. a per-signature chain
	 * keeps exactly that walk and drops the unrelated records. */
	aclspv_wrd_t	m_bkt_next;
} aclcur_opdedup_t;

/** no record follows. */
#define	ACLCUR_OPDEDUP_NIL	0xFFFFFFFFu

/** find an already-emitted instruction of this signature whose block DOMINATES
 * the current one, so it can be reused; 0 when none.
 *
 * dominance is checked against the record's stamped block and depth (see
 * aclcur_opdedup_t). the scratch is no longer cleared per block, so a hit can
 * come from any dominating block — that is the point of the change. */
ae2f_ccpure aclcur_id_t aclcur_opdedup_find(
		aclspv_wrd_t	c_cls,
		enum SpvOp_		c_op,
		aclty_id_t		c_ty,
		aclspv_vid_t		c_o0,
		aclspv_vid_t		c_o1,
		aclspv_vid_t		c_o2,
		h_aclspv_ctx_t		h_ctx
		);

/** record a freshly-minted instruction so a later equal one can reuse it. */
aclspv_bool_t aclcur_opdedup_add(
		aclspv_wrd_t	c_cls,
		enum SpvOp_		c_op,
		aclty_id_t		c_ty,
		aclspv_vid_t		c_o0,
		aclspv_vid_t		c_o1,
		aclspv_vid_t		c_o2,
		aclcur_id_t		c_id,
		h_aclspv_ctx_t		h_ctx
		);

/** drop every record: a new FUNCTION starts a new dedup scope.
 *
 * NOTE: this is no longer called per block. it used to be called from
 * aclcur_cfg_lbl on every label open, which capped dedup at one block;
 * dominance now decides reuse, so the table has to outlive the block. */
void aclcur_opdedup_reset(h_aclspv_ctx_t h_ctx);

aclspv_vid_t aclcur_cfg_op1(
		aclspv_id_reserved_t c_newid_opt,
		enum SpvOp_ c_op,
		aclty_id_t c_ty,
		aclcur_vid_t c_o0,
		h_aclspv_ctx_t	h_ctx
		);

/** one-operand instruction that must NOT be folded into an equal one.
 *
 * aclcur_cfg_op1 reuses an identical instruction earlier in the block, which
 * is sound only while the two are interchangeable. an instruction carrying a
 * DECORATION is not: `OpCooperativeMatrixConvertUseEXT` reads the same operand
 * twice, once with `CooperativeMatrixTransposeEXT` on its result and once
 * without, and folding them would decorate the wrong one — or lose a
 * transpose.
 *
 * @see aclcur_cfg_op1
 * */
aclspv_vid_t aclcur_cfg_op1n(
		aclspv_id_reserved_t c_newid_opt,
		enum SpvOp_ c_op,
		aclty_id_t c_ty,
		aclcur_vid_t c_o0,
		h_aclspv_ctx_t	h_ctx
		);

/** one-operand instruction whose operand is a RAW id rather than a value
 * node: the operand is emitted verbatim and is neither validated by
 * aclcur_get_load nor refcounted.
 *
 * an address is exactly this case — a register's id IS its storage address
 * and a register carries no ACLCUR_FLAG0_VALUE, so it can never pass
 * aclcur_cfg_op1's operand check. address-of and the view chain need it.
 * @see aclcur_cfg_op1 for the validated, refcounted form.
 * */
/** one-operand instruction whose operand is a RAW id rather than a value
 * node: [op|5][ty][id][raw_o0][imm].
 *
 * OpAccessChain's shape, whose Base is a register id. @see aclcur_cfg_op1r
 * */
aclspv_vid_t aclcur_cfg_op1ri(
		aclspv_id_reserved_t c_newid_opt,
		enum SpvOp_ c_op,
		aclty_id_t c_ty,
		aclspv_vid_t c_o0,
		aclspv_wrd_t c_imm,
		h_aclspv_ctx_t	h_ctx
		);

/**
 * one-operand instruction whose operand is a RAW id, not a value node.
 *
 * the normal aclcur_cfg_op1 routes its operand through aclcur_get_load,
 * which requires a node carrying ACLCUR_FLAG0_VALUE. that is right for an
 * SSA operand, but an ADDRESS has no such node: a register's id is its
 * storage address, and a register deliberately carries no VALUE flag.
 * address-of (`&x`) and the view chain both land here — the address is
 * emitted verbatim, exactly as a constant operand would be.
 *
 * the raw operand takes no reference: it is backed by no node.
 *
 * @see aclcur_cfg_op1, whose operand is validated and refcounted.
 * */
aclspv_vid_t aclcur_cfg_op1r(
		aclspv_id_reserved_t c_newid_opt,
		enum SpvOp_ c_op,
		aclty_id_t c_ty,
		aclspv_vid_t c_o0,
		h_aclspv_ctx_t	h_ctx
		);

aclspv_vid_t aclcur_cfg_op2(
		aclspv_id_reserved_t c_newid_opt,
		enum SpvOp_ c_op,
		aclty_id_t c_ty,
		aclcur_vid_t c_o0,
		aclcur_vid_t c_o1,
		h_aclspv_ctx_t	h_ctx
		);

aclspv_vid_t aclcur_cfg_op3(
		aclspv_id_reserved_t c_newid_opt,
		enum SpvOp_ c_op,
		aclty_id_t c_ty,
		aclspv_vid_t c_o0,
		aclspv_vid_t c_o1,
		aclspv_vid_t c_o2,
		h_aclspv_ctx_t	h_ctx
		);

/** one value operand plus an immediate literal word: same 5-word emission
 * shape as an op2 (SpvOpCompositeExtract, SpvOpAccessChain-style indexes).
 * @warning c_imm is a literal, not an id — it is emitted verbatim and must
 * not be referenced/refcounted. */
aclspv_vid_t aclcur_cfg_op1i(
		aclspv_id_reserved_t c_newid_opt,
		enum SpvOp_ c_op,
		aclty_id_t c_ty,
		aclspv_vid_t c_o0,
		aclspv_wrd_t c_imm,
		h_aclspv_ctx_t	h_ctx
		);

/** two value operands plus an immediate literal word: same 6-word
 * emission shape as an op3 (SpvOpCompositeInsert: object, composite,
 * index).
 * @warning c_imm is a literal, not an id — it is emitted verbatim and
 * must not be referenced/refcounted. */
aclspv_vid_t aclcur_cfg_op2i(
		aclspv_id_reserved_t c_newid_opt,
		enum SpvOp_ c_op,
		aclty_id_t c_ty,
		aclspv_vid_t c_o0,
		aclspv_vid_t c_o1,
		aclspv_wrd_t c_imm,
		h_aclspv_ctx_t	h_ctx
		);

/** result-less two-operand instruction (SpvOpStore): [op|3][o0][o1].
 *
 * SpvOpStore carries neither Result Type nor Result, so none of the opN
 * shapes fit — their emitters always write a type and a result id. the node
 * is emitted in the emit pass like every other instruction, so it lands
 * after the instructions its operands came from; appending words during
 * evaluation instead would order it before them.
 *
 * the operands are referenced, so the emit pass does not drop the
 * instruction either of them came from.
 *
 * @return the new node id, or 0 on failure.
 * */
aclcur_id_t aclcur_cfg_st(
		enum SpvOp_	c_op,
		aclspv_vid_t	c_o0,
		aclspv_vid_t	c_o1,
		h_aclspv_ctx_t	h_ctx
		);

#include "./op/emit.h"

/** the result-less, id-free-operand instructions (the barriers). */
#include "./op/none.h"

#endif
