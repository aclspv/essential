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

#include "./dfs.h"
#include "./reach.h"
#include "./dom.h"
#include "../util.h"

typedef struct {
	aclspv_bool_t	m_ret;
	aclspv_id_t	m_tar_lbl;
} s_reachable_t;

ae2f_ccpure static enum ACLCUR_LBL_DFS_ s_reachable(
		h_aclcur_t		h_child,
		ae2f_unused h_aclcur_t	h_par_opt,
		void* ae2f_restrict	rdwr_client
		) {
	s_reachable_t* ae2f_restrict p = rdwr_client;
	if(p->m_tar_lbl == h_child->m_id) {
		p->m_ret = 1;
		return ACLCUR_LBL_DFS_BREAK;
	}

	return ACLCUR_LBL_DFS_IN;
}

aclspv_bool_t aclcur_lbl_is_reachable(
		aclcur_lblid_t c_root,
		aclcur_lblid_t c_child,
		h_aclspv_ctx_t h_ctx) {
	s_reachable_t r;
	r.m_tar_lbl	= c_child;
	r.m_ret		= 0;

	aclcur_lbl_dfs(c_root, s_reachable, &r, h_ctx);

	return r.m_ret;
}

typedef struct {
	aclspv_bool_t	m_ret;
	aclspv_id_t	m_tar_lbl;
	h_aclspv_ctx_t	m_ctx;
} s_reachable_uc_t;

ae2f_ccpure static enum ACLCUR_LBL_DFS_ s_reachable_uc(
		h_aclcur_t		h_child,
		ae2f_unused h_aclcur_t	h_par_opt,
		void* ae2f_restrict	rdwr_client
		) {
	s_reachable_uc_t* ae2f_restrict p = rdwr_client;

	if(p->m_tar_lbl == h_child->m_id) {
		p->m_ret = 1;
		return ACLCUR_LBL_DFS_BREAK;
	}

	{
		const aclcur_t* p_tail = aclcur_lbl_tail1_c(h_child);

		switch(p_tail ? aclcur_term_of(p_tail) : (aclspv_wrd_t)ACLCUR_TERM_NONE) {
			case ACLCUR_TERM_JC:
			case ACLCUR_TERM_SW:
				return ACLCUR_LBL_DFS_CONTINUE;

			default:
				break;
		}
	}

	return ACLCUR_LBL_DFS_IN;
}

aclspv_bool_t aclcur_lbl_is_reachable_uc(
		aclcur_lblid_t c_root,
		aclcur_lblid_t c_child,
		h_aclspv_ctx_t h_ctx) {
	s_reachable_uc_t r;
	r.m_tar_lbl	= c_child;
	r.m_ret		= 0;
	r.m_ctx		= h_ctx;

	aclcur_lbl_dfs(c_root, s_reachable_uc, &r, h_ctx);

	return r.m_ret;
}

/** true iff a successor of c_lbl can reach c_lbl back: the block
 * participates in a cycle (a loop block: header, body, or the continue
 * trampoline).
 *
 * the dominance bundle answers this EXACTLY while it is current — a natural
 * loop is the set of blocks its header dominates that also reach the latch,
 * so the header, every body block and the latch are members and the loop's
 * exit is not. a current bundle therefore settles the whole question in O(1).
 *
 * the walk below is for when it is NOT current: mid-carve the graph is
 * incomplete, so there is nothing to answer from, and the walk is the only
 * correct source. it is the same answer, computed the slow way. */
aclspv_bool_t aclcur_lbl_in_cycle(
		aclcur_lblid_t c_lbl,
		h_aclspv_ctx_t h_ctx) {
	h_aclcur_t p_lbl;
	h_aclcur_t p_tail;
	aclspv_wrd_t i;
	aclspv_id_t succ[4];

	/** a current bundle settles it; otherwise the walk below does. */
	if(aclcur_dom_in_cycle(c_lbl, h_ctx))
		return 1;

	ae2f_ifnezerr(!(p_lbl = aclcur_get_node(c_lbl, h_ctx))
			|| p_lbl->m_class != ACLCUR_LBL)
		return 0;

	p_tail = aclcur_lbl_tail1(p_lbl);

	if(!p_tail)
		return 0;

	switch(aclcur_term_of(p_tail)) {
		case ACLCUR_TERM_J:
			succ[0] = p_tail->m_d.m_j.m_lbl;
			i = 1;
			break;

		case ACLCUR_TERM_JC:
			succ[0] = p_tail->m_d.m_jc.m_lbl_true;
			succ[1] = p_tail->m_d.m_jc.m_lbl_false;
			i = 2;
			if(p_tail->m_d.m_jc.m_merge)
				succ[i++] = p_tail->m_d.m_jc.m_merge;
			if(p_tail->m_d.m_jc.m_continue)
				succ[i++] = p_tail->m_d.m_jc.m_continue;
			break;

		case ACLCUR_TERM_SW: {
			aclspv_wrd_t idx = p_tail->m_d.m_sw.m_cases_head;

			if(p_tail->m_d.m_sw.m_merge
					&& aclcur_lbl_is_reachable(
						p_tail->m_d.m_sw.m_merge
						, c_lbl
						, h_ctx))
				return 1;

			if(p_tail->m_d.m_sw.m_default
					&& aclcur_lbl_is_reachable(
						p_tail->m_d.m_sw.m_default
						, c_lbl
						, h_ctx))
				return 1;

			while(idx) {
				h_aclcur_t p_case = aclcur_get_node_idx(idx, h_ctx);

				if(!p_case || p_case->m_class != ACLCUR_SW_CASE)
					break;

				if(p_case->m_d.m_sw_case.m_lbl
						&& aclcur_lbl_is_reachable(
							p_case->m_d.m_sw_case.m_lbl
							, c_lbl
							, h_ctx))
					return 1;

				idx = p_case->m_d.m_sw_case.m_nxt;
			}

			return 0;
		}

		default:
			return 0;
	}

	while(i-->0) {
		/** a successor that reaches c_lbl back closes a cycle. the
		 * per-successor form avoids the trivial self-match of
		 * aclcur_lbl_is_reachable(c_lbl, c_lbl, h_ctx) (which matches
		 * the DFS root itself, i.e. every block); a self-edge counts
		 * as a cycle through the reachability root match. */
		if(succ[i]
		&& aclcur_lbl_is_reachable(succ[i], c_lbl, h_ctx))
			return 1;
	}

	return 0;
}
