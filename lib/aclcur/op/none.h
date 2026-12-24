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

#ifndef	aclcur_op_none_h
#define	aclcur_op_none_h

#include <aclcur.h>
#include <aclctx/id.h>

#include <aclspv.h>

/**
 * construction of the instructions that carry NO Result Type and NO Result:
 *
 *   SpvOpControlBarrier          [op|4][execution scope][memory scope][semantics]
 *   SpvOpMemoryBarrier           [op|3][memory scope][semantics]
 *   SpvOpControlBarrierArriveEXT [op|4][execution scope][memory scope][semantics]
 *   SpvOpControlBarrierWaitEXT   [op|4][execution scope][memory scope][semantics]
 *   SpvOpEmitMeshTasksEXT        [op|4 or 5][group x][group y][group z][payload]
 *
 * this is the ACLCUR_OPX shape (a linked operand chain, so the words are
 * appended in program order and emitted later like every other instruction)
 * with a zero type: EMIT_aclcur_opx writes a type and a result id only for a
 * value node, and these instructions have neither.
 *
 * the words are scope / memory-semantics values, not ids. OpControlBarrier and
 * OpMemoryBarrier still take them as id operands, so `aclcur_cfg_barrier`
 * folds each one into an OpConstant of the builtin's own u32 parameter type.
 * */

/** @return the new node id, or 0 on failure. */
aclcur_id_t aclcur_cfg_barrier(
		enum SpvOp_	c_op,
		const aclspv_wrd_t	c_words[],
		aclspv_wrd_t		c_num,
		h_aclspv_ctx_t		h_ctx
		);

/** SpvOpMemoryNamedBarrier: [op|4][named barrier][memory scope][semantics].
 *
 * the first operand is a VALUE — the object `aclspv_nbar_init` made — not a
 * scope/semantics constant; the other two are folded into OpConstants exactly
 * as `aclcur_cfg_barrier` folds its words. the named barrier is referenced so
 * its initialisation is not dropped.
 *
 * @return the new node id, or 0 on failure.
 * */
aclcur_id_t aclcur_cfg_nmembar(
		aclcur_vid_t		c_bar,
		aclspv_wrd_t		c_scope_mem,
		aclspv_wrd_t		c_sem,
		h_aclspv_ctx_t		h_ctx
		);

/** SpvOpEmitMeshTasksEXT: [op|4 or 5][group x][group y][group z][payload].
 *
 * the three counts are VALUEs (u32 scalars) — they are referenced so their
 * producing instructions survive. `c_payload_opt` is the `TaskPayloadWorkgroupEXT`
 * OpVariable itself (0: no payload operand). the instruction has no Result
 * Type and no Result.
 *
 * @return the new node id, or 0 on failure.
 * */
aclcur_id_t aclcur_cfg_emitmesh(
		aclspv_vid_t		c_x,
		aclspv_vid_t		c_y,
		aclspv_vid_t		c_z,
		aclspv_id_t		c_payload_opt,
		h_aclspv_ctx_t		h_ctx
		);

/** a result-less instruction with NO operands: SpvOpTerminateRayKHR and
 * SpvOpIgnoreIntersectionKHR (the any-hit stage's terminators). the node
 * carries no type and no value, so the emitter writes just the opcode word.
 *
 * @return the new node id, or 0 on failure.
 * */
aclcur_id_t aclcur_cfg_opx_none(
		enum SpvOp_		c_op,
		h_aclspv_ctx_t		h_ctx
		);

/** a result-less instruction with explicit operands: e.g. SpvOpTraceRayKHR
 * (11 operands) and SpvOpExecuteCallableKHR (2).
 *
 * `c_is_val` (NULL: none) marks the operands that are VALUEs whose producing
 * instruction must survive; an operand that is a storage object (the payload
 * OpVariable) is left unmarked.
 *
 * @return the new node id, or 0 on failure.
 * */
aclcur_id_t aclcur_cfg_opx_none_n(
		enum SpvOp_			c_op,
		const aclspv_id_t		c_ids[],
		aclspv_wrd_t			c_num,
		const unsigned char*		c_is_val,
		h_aclspv_ctx_t			h_ctx
		);

#endif
