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

/** @file term.h
 *
 * the one place that answers "does this node terminate its block, and how".
 *
 * a block's last node (its TAIL) is the terminator. the consumers — the
 * reachability / dominance / liveness analyses and the termination pass —
 * used to each enumerate the node classes that terminate a block; that made a
 * new terminator (the task stage's `OpEmitMeshTasksEXT`) a change to every one
 * of them. they all ask here instead.
 * */

#ifndef	aclcur_term_h
#define	aclcur_term_h

#include "./class.h"

struct aclcur;

/** what a node does to its block. */
enum aclcur_term_ {
	/** not a terminator: the block falls through to the next label. */
	ACLCUR_TERM_NONE = 0,

	/** `OpBranch` (a jump: break / continue / goto) */
	ACLCUR_TERM_J,

	/** `OpBranchConditional` (an if / loop header) */
	ACLCUR_TERM_JC,

	/** `OpSwitch` */
	ACLCUR_TERM_SW,

	/** `OpReturn` / `OpReturnValue` (an `ACLCUR_RET` with no value / with one) */
	ACLCUR_TERM_RET,

	/** `OpUnreachable` */
	ACLCUR_TERM_UNREACHABLE,

	/** `OpEmitMeshTasksEXT`: the task stage's emit, a terminator of the
	 * invocation. */
	ACLCUR_TERM_EMIT,

	/** `OpIgnoreIntersectionKHR`: the any-hit stage ignores this intersection
	 * and continues with the next candidate. a terminator. */
	ACLCUR_TERM_RAY_IGNORE,

	/** `OpTerminateRayKHR`: the any-hit stage accepts this hit. a terminator. */
	ACLCUR_TERM_RAY_TERMINATE
};

/** the terminator kind of one node; `ACLCUR_TERM_NONE` when the node falls
 * through.
 *
 * this is the single classification: any new terminating instruction is added
 * HERE, and every consumer that asks this function sees it. */
aclspv_wrd_t	aclcur_term_of(const struct aclcur* p_node);

/** true when the node terminates its block (`aclcur_term_of` != NONE). */
aclspv_bool_t	aclcur_term_is(const struct aclcur* p_node);

/** the tail of the block opened by label `p_lbl`: its last node
 * (`p_lbl[m_nop - 1]`), or 0 when the label has no body node at all.
 *
 * the block's region is the `m_nop` nodes starting at the label; every
 * block-tail reader (lbl.c's open check, the dominance and liveness successor
 * walks, the termination pass) uses this. */
struct aclcur*	aclcur_lbl_tail1(struct aclcur* p_lbl);
const struct aclcur*	aclcur_lbl_tail1_c(const struct aclcur* p_lbl);

/** true when the block opened by label `p_lbl` ends in a terminator. */
aclspv_bool_t	aclcur_lbl_terminated(const struct aclcur* p_lbl);

#endif
