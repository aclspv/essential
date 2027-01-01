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

#include "./term.h"
#include "./common.h"

#include <ae2f/cc/tail.h>

aclspv_wrd_t	aclcur_term_of(const struct aclcur* p_node) {
	if(!p_node)
		return (aclspv_wrd_t)ACLCUR_TERM_NONE;

	switch(p_node->m_class) {
		case ACLCUR_J:
			return (aclspv_wrd_t)ACLCUR_TERM_J;

		case ACLCUR_JC:
			return (aclspv_wrd_t)ACLCUR_TERM_JC;

		case ACLCUR_SW:
			return (aclspv_wrd_t)ACLCUR_TERM_SW;

		case ACLCUR_RET:
			return (aclspv_wrd_t)ACLCUR_TERM_RET;

		case ACLCUR_UNREACHABLE:
			return (aclspv_wrd_t)ACLCUR_TERM_UNREACHABLE;

		case ACLCUR_OPX:
			/** a result-less instruction terminates only when it IS a
			 * terminating instruction: the task stage's emit, and the
			 * two any-hit stage terminators. */
			switch((uint_least32_t)p_node->m_d.m_opx.m_op) {
				case (uint_least32_t)SpvOpEmitMeshTasksEXT:
					return (aclspv_wrd_t)ACLCUR_TERM_EMIT;

				case (uint_least32_t)SpvOpIgnoreIntersectionKHR:
					return (aclspv_wrd_t)ACLCUR_TERM_RAY_IGNORE;

				case (uint_least32_t)SpvOpTerminateRayKHR:
					return (aclspv_wrd_t)ACLCUR_TERM_RAY_TERMINATE;

				default:
					return (aclspv_wrd_t)ACLCUR_TERM_NONE;
			}

		default:
			return (aclspv_wrd_t)ACLCUR_TERM_NONE;
	}
}

aclspv_bool_t	aclcur_term_is(const struct aclcur* p_node) {
	return (aclspv_bool_t)(aclcur_term_of(p_node)
			!= (aclspv_wrd_t)ACLCUR_TERM_NONE);
}

/** a node that sits in a block's region but owns no position in the emitted
 * instruction stream: the OPX operand links and the value trackers / boxes are
 * bookkeeping, and a PHI is hoisted to the block head when the block's loads
 * resolve. a tail search skips a trailing run of these. */
static aclspv_bool_t s_tail_skip(const struct aclcur* p) {
	switch(p->m_class) {
		case ACLCUR_OPX_MBR:
		case ACLCUR_VTRACK:
		case ACLCUR_BOX:
		case ACLCUR_PHI:
		case ACLCUR_RESERVED:
			return 1;

		default:
			return 0;
	}
}

/** the block's tail: the last node of its region that sits in the emitted
 * stream (`p_lbl[m_nop - 1]` minus the trailing bookkeeping). 0 when the block
 * has no body node at all. */
static const struct aclcur* s_tail(const struct aclcur* p_lbl) {
	aclspv_wrd_t i;

	if(!p_lbl || p_lbl->m_class != ACLCUR_LBL
			|| p_lbl->m_d.m_lbl.m_nop < 2u)
		return 0;

	for(i = p_lbl->m_d.m_lbl.m_nop; i --> 1u; ) {
		const struct aclcur* p = &p_lbl[i];

		if(!s_tail_skip(p))
			return p;
	}

	return 0;
}

struct aclcur*	aclcur_lbl_tail1(struct aclcur* p_lbl) {
	const struct aclcur* p = s_tail(p_lbl);
	return p ? (struct aclcur*)(void*)p : 0;
}

const struct aclcur*	aclcur_lbl_tail1_c(const struct aclcur* p_lbl) {
	ae2fcc_tail_f return s_tail(p_lbl);
}

aclspv_bool_t	aclcur_lbl_terminated(const struct aclcur* p_lbl) {
	return aclcur_term_is(aclcur_lbl_tail1_c(p_lbl));
}
