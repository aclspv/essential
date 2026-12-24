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

/** @file aclcur/ra/loopvec_i.h
 * the shared state of the loop-vectorisation stage. not public.
 *
 * THE STAGE IS SPLIT INTO SEPARATE PASSES ON PURPOSE. a single pass that
 * decided, rewrote, guarded and prologued a loop would have to hold every
 * intermediate decision in local state, and a failure halfway through would be
 * invisible to the next pass. instead each pass reads what the previous one
 * RECORDED and writes only its own answer, so the table is always a complete
 * description of how far each candidate got:
 *
 *   1. aclcur_vec_prep_run      ANALYSIS.  index the loops, judge each one.
 *   2. aclcur_vec_split_run     TRANSFORM. the statically-divisible fast path.
 *   3. aclcur_vec_guard_run     TRANSFORM. the runtime divisibility guard.
 *   4. aclcur_vec_epilogue_run  TRANSFORM. the scalar remainder loop.
 *
 * a candidate that fails a later pass simply keeps the verdict the earlier one
 * gave it, and the passes that follow skip it. that is why the verdict is a
 * MONOTONIC STATE and not a set of independent flags.
 *
 * WHAT VECTORISATION CAN AND CANNOT SEE. the element access is not a LOAD /
 * STORE operand: `a[i]` is a VIEW register (a parent link, formerly ACLCUR_FLAG0_REG_ALIAS2) carrying
 * m_step == ACLCUR_REGVIEW_STEP_ELEMENT and m_id_idx == <i>. that is what this
 * stage reads, and it is the ONLY thing that survives the carve. a step whose
 * landing type is not an aggregate (a scalar pointee stepped by pointer
 * arithmetic) is refused for the same reason the view layer refuses it: only a
 * physical addressing model defines such a step.
 * */

#ifndef	aclcur_ra_loopvec_i_h
#define aclcur_ra_loopvec_i_h

#include <aclspv.h>
#include <aclspv/vec.h>
#include "../class.h"
#include "../reg.h"
#include "../util.h"
#include "./stage.h"
#include "./ra.h"
#include "./ra_i.h"

/** no candidate. */
#define	ACLCUR_VEC_NIL		0xFFFFFFFFu

/** how far a candidate got. MONOTONIC: a later pass may only raise it, and
 * only the pass named for a step decides that step's value. */
enum aclcur_vec_state {
	/** the loop exists but nothing has judged it yet. */
	ACLCUR_VEC_FOUND = 0,

	/** judged: THIS loop cannot be vectorised, and m_why says why. terminal. */
	ACLCUR_VEC_REJECTED,

	/** judged vectorisable, but no pass has rewritten it yet. */
	ACLCUR_VEC_CANDIDATE,

	/** the body was rewritten to the vector width (pass 2 or 3). */
	ACLCUR_VEC_REWRITTEN,

	/** the scalar remainder loop was built (pass 4). only a guarded rewrite
	 * (pass 3) needs one; a statically-divisible rewrite is exact and stops
	 * at REWRITTEN. */
	ACLCUR_VEC_DONE
};

/** why a loop was refused. the number is reported, never a string: the passes
 * that reject are not allowed to allocate, so a message can only be a literal
 * chosen by a switch. */
enum aclcur_vec_why {
	ACLCUR_VEC_WHY_NONE = 0,

	/** more than one block reachable outside the loop's set: not a natural
	 * single-latch loop this stage knows how to rewrite. */
	ACLCUR_VEC_WHY_NOT_REDUCIBLE,

	/** the header's condition does not read a single induction register
	 * against a loop-invariant bound. */
	ACLCUR_VEC_WHY_NO_INDUCTION,

	/** the induction register is updated by anything but `iv = iv + <lit>`. */
	ACLCUR_VEC_WHY_BAD_IV_STEP,

	/** the induction step is not a literal, so the trip count, and therefore
	 * the remainder, cannot be spelled. */
	ACLCUR_VEC_WHY_IV_STEP_NOT_LITERAL,

	/** the trip count is below the vector width: there is nothing to widen. */
	ACLCUR_VEC_WHY_TRIP_TOO_SMALL,

	/** a body instruction is not element-wise: its result is not a pure
	 * function of loop-invariant values and the induction register. */
	ACLCUR_VEC_WHY_NOT_ELEMENTWISE,

	/** a store aliases a load of the same loop, or two stores alias each
	 * other: a loop-carried dependence, so lanes are not independent. */
	ACLCUR_VEC_WHY_DEPENDENCE,

	/** the access is not a unit stride over the induction register. */
	ACLCUR_VEC_WHY_NOT_UNIT_STRIDE,

	/** the element access is a pointer step into a non-aggregate pointee,
	 * which only a physical addressing model defines. see file comment. */
	ACLCUR_VEC_WHY_NEEDS_PHYSICAL,

	/** a body block holds a terminator this stage does not rewrite (a
	 * switch, a return, an unreachable). */
	ACLCUR_VEC_WHY_BAD_TERMINATOR,

	/** the stage found the loop sound but the vector width is not supported
	 * by the element type. */
	ACLCUR_VEC_WHY_BAD_WIDTH
};

/** one judged loop. */
typedef struct aclcur_vec_cand {
	/** the natural-loop header label id (dom's answer), the identity of this
	 * record. 0 terminates the table. */
	aclcur_lblid_t	m_header;

	/** the single latch: the block whose back edge closes the loop. */
	aclcur_lblid_t	m_latch;

	/** the exit block the header's false edge names. */
	aclcur_lblid_t	m_exit;

	/** enum aclcur_vec_state. */
	aclspv_wrd_t	m_state;

	/** enum aclcur_vec_why. only meaningful with m_state == REJECTED. */
	aclspv_wrd_t	m_why;

	/** the induction register (an ACLCUR_REG node id). */
	aclspv_vid_t	m_iv;

	/** the induction VALUE the header compares — a phi for a loop-carried
	 * variable. this is what an element view's index names. */
	aclspv_vid_t	m_iv_val;

	/** the literal step the induction register is advanced by. */
	aclspv_wrd_t	m_iv_step;

	/** the loop-invariant value the induction register is compared against
	 * (a value id, literal or not). */
	aclspv_vid_t	m_bound;

	/** the comparison opcode (enum SpvOp_) the header tests. */
	aclspv_wrd_t	m_cmp_op;

	/** the vector width this loop was judged at. */
	aclspv_wrd_t	m_width;

	/** the trip count when it is a LITERAL, and whether it is. a literal
	 * count lets pass 2 be exact and skip the guard and the epilogue. */
	aclspv_wrd_t	m_trip;
	aclspv_bool_t	m_trip_literal;

	/** the element type the lanes carry (a semantic type id). */
	aclty_id_t	m_elm_ty;

	/** the vector type the rewritten body loads and stores, 0 until a
	 * rewriting pass mints it. */
	aclty_id_t	m_vec_ty;

	/** the guard rewrite's hand-off to the epilogue (pass 4): the label id
	 * of the saved SCALAR copy of the body block, 0 until pass 3 rewrote the
	 * loop. pass 4 installs it as the epilogue's body. */
	aclcur_lblid_t	m_epi_body;

	/** clear until pass 3 takes the loop under the runtime guard; tells pass
	 * 4 the loop wants an epilogue (a split rewrite is exact and does not). */
	aclspv_bool_t	m_guarded;
} aclcur_vec_cand_t;

/** the stage's per-function state, living in the RA bundle's tail vec. */
typedef struct aclcur_vec_ra {
	/** candidates, one per natural loop in cursor order, ACLCUR_VEC_NIL-free
	 * and terminated by a 0 m_header. */
	x_aclspv_vec	m_cand;
	aclspv_wrd_t	m_ncand;

	/** how many loops each pass REWROTE, so a test can tell "the pass ran and
	 * found nothing" from "the pass never ran". */
	aclspv_wrd_t	m_num_split;
	aclspv_wrd_t	m_num_guard;
	aclspv_wrd_t	m_num_epilogue;
} aclcur_vec_ra_t;

/** the vector width this stage uses for an element type, or 0 when the type
 * cannot be widened. 8 lanes for a 1-byte element, 4 for 2 and 4 bytes, 2 for
 * 8 bytes. */
aclspv_wrd_t	aclcur_vec_width(aclty_id_t c_elm_ty, h_aclspv_ctx_t h_ctx);

/* ================================================================== */
/* the shared table                                                    */
/* ================================================================== */

/** the stage's state in the RA bundle. c_create allocates it on first use;
 * c_create == 0 only looks. returns 0 when there is no bundle, or when it has
 * no state and c_create is clear. defined in ./loopvec.c. */
aclcur_vec_ra_t*	aclcur_vec_ra(aclspv_bool_t c_create, h_aclspv_ctx_t h_ctx);

/** release the stage's inner tables, keeping the bundle struct. safe on a
 * bundle that never ran the stage. defined in ./loopvec.c. */
void	aclcur_vec_ra_fini(struct aclcur_ra* ae2f_restrict rdwr_ra);

/** candidate c_i of the table, or 0 when the index is out of range. */
aclcur_vec_cand_t*	aclcur_vec_cand_at(
		aclcur_vec_ra_t* ae2f_restrict	rdwr_vec,
		aclspv_wrd_t			c_i);

/* ================================================================== */
/* the passes                                                          */
/* ================================================================== */

/** 1. ANALYSIS. index every natural loop and judge it, recording the verdict.
 * mutates nothing. */
aclspv_compile_t	aclcur_vec_prep_run(h_aclspv_ctx_t h_ctx);

/** 2. TRANSFORM. the statically-divisible fast path: a loop whose trip count
 * is a literal multiple of the width needs no guard and no epilogue. */
aclspv_compile_t	aclcur_vec_split_run(h_aclspv_ctx_t h_ctx);

/** 3. TRANSFORM. the runtime divisibility guard, for a loop whose trip count
 * is not a provable multiple of the width. */
aclspv_compile_t	aclcur_vec_guard_run(h_aclspv_ctx_t h_ctx);

/** mint the DESCRIPTOR ALIAS a vectorised object needs: one more OpVariable at
 * the SAME DescriptorSet/Binding, typed `vec<N>[]` with ArrayStride N*sizeof(T).
 *
 * this is the Logical-addressing mechanism for a widened load: an
 * OpAccessChain cannot yield a vector pointer into a scalar array, so the ARRAY
 * has to be re-declared. Vulkan permits overlapping set/binding values outright
 * ("an array of buffer descriptors can be used with multiple different block
 * layouts"); see ./alias.c for the quoted text.
 *
 * the original type is never mutated — the widening only adds.
 *
 * @return the alias's OpVariable result id, or 0 when the object cannot be
 * aliased (no recorded binding, not StorageBuffer, or an allocation failure).
 * a 0 return means the caller keeps that loop SCALAR. */
aclspv_vid_t	aclcur_vec_alias_mint(
		aclcur_idx_t	c_box,
		aclty_id_t	c_vec_ty,
		aclspv_wrd_t	c_width,
		aclty_id_t	c_elm_ty,
		aclty_id_t* ae2f_restrict	wr_arr_ty,
		h_aclspv_ctx_t	h_ctx);

/** 4. TRANSFORM. the scalar remainder loop a guarded rewrite leaves behind. */
aclspv_compile_t	aclcur_vec_epilogue_run(h_aclspv_ctx_t h_ctx);

/** widen the staged element access for one candidate: alias the storage
 * object, splice `iv / N`, repoint the chains and propagate the vector type
 * over the element-wise ops. [c_lo, c_hi) is the stage extent of the block
 * that owns the chains and c_idx_val is the value they index with. called by
 * split and guard on the staged buffer. defined in ./split.c. */
aclspv_bool_t	aclcur_vec_widen_body(
		aclcur_vec_cand_t* ae2f_restrict	rdwr_c,
		aclcur_stage_t* ae2f_restrict		wr_st,
		aclspv_wrd_t				c_lo,
		aclspv_wrd_t				c_hi,
		aclspv_vid_t				c_idx_val,
		h_aclspv_ctx_t				h_ctx);

#endif
