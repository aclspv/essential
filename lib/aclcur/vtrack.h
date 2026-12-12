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

/** @file aclcur/vtrack.h
 * the value-tracker class: memoization separated from aliasing.
 *
 * WHY. aclcur_t carried the per-branch value cache (m_val, m_val_mask,
 * m_val_lit, m_val_gen, m_val_alias) on EVERY node, so a register that owns
 * storage and a register that merely views that storage each carried their own
 * copy. keeping those copies coherent is what forced aclcur_reg_untrack to walk
 * the ALIAS2 ancestors AND descendants on every write — a graph walk whose only
 * job was synchronising duplicated caches.
 *
 * WHAT. a tracker is a node (ACLCUR_VTRACK) that owns the cache for ONE storage
 * object, and a TREE of child trackers for its sub-paths — the memoization
 * mirror of the register graph's m_id_child_head shape. the owner register
 * views the root tracker; a view register names no tracker at all and reaches
 * its sub-value through its own chain.
 *
 * THE INVARIANT, and it is the whole point: a view never holds a tracker. the
 * only way to obtain one is through an owner (aclcur_reg_tracker), which
 * resolves the owner first. every memo read and write goes through that.
 * */

#ifndef	aclcur_vtrack_h
#define aclcur_vtrack_h

#include <aclspv.h>
#include <acltrl/common.h>

/** mint a tracker node under c_parent (0 for a storage object's root) and link
 * it into the parent's child list. called ONLY from the register/view creation
 * sites. */
aclspv_id_t	aclcur_vtrack_mint(
		aclspv_id_t		c_parent,
		aclspv_wrd_t		c_step,
		aclspv_id_t		c_idx,
		h_aclspv_ctx_t	h_ctx);

/** the tracker of c_reg's value, or 0 when the register owns no storage.
 *
 * resolves c_reg to its OWNER (a view names the owner, never a tracker), then
 * returns the owner's root tracker, then walks the sub-path the register's own
 * chain describes. the returned tracker is the one whose memo describes THIS
 * register's value. */
aclspv_id_t	aclcur_reg_tracker(aclspv_id_t c_reg, h_aclspv_ctx_t h_ctx);

/** read the memoized VALUE of c_reg (0 when nothing is tracked). a view reads
 * its owner's tracker, then the sub-tracker its chain names — never a tracker
 * of its own. */
aclspv_id_t	aclcur_reg_memo_val(aclspv_id_t c_reg, h_aclspv_ctx_t h_ctx);

/** is c_reg's memo live (the old ACLCUR_FLAG0_REG_TRACKED, read through the
 * tracker)? */
aclspv_bool_t	aclcur_reg_memo_tracked(aclspv_id_t c_reg, h_aclspv_ctx_t h_ctx);

/** the alias watermark the memo was taken at. */
aclspv_wrd_t	aclcur_reg_memo_alias(aclspv_id_t c_reg, h_aclspv_ctx_t h_ctx);

/** record value c_val in c_reg's tracker as tracked, at the current var
 * generation and alias watermark. */
void		aclcur_reg_memo_track(
		aclspv_id_t	c_reg,
		aclspv_id_t	c_val,
		h_aclspv_ctx_t	h_ctx);

/** record c_reg's memo as untracked (value 0). */
void		aclcur_reg_memo_untrack(aclspv_id_t c_reg, h_aclspv_ctx_t h_ctx);

/** the state a tracker memoizes. these were the aclcur_t fields a register
 * used to carry directly. */
typedef struct aclcur_vtrack_state {
	/** the tracked value id (0 when nothing is tracked). */
	aclspv_id_t	m_val;

	/** the literal it was folded to, when m_mask says so. */
	acltrl_t	m_lit;

	/** see enum ACLUTIL_LITERAL_. */
	aclspv_wrd_t	m_mask;

	/** the var generation the memo was taken at. */
	aclspv_wrd_t	m_gen;

	/** the alias watermark the memo was taken at. */
	aclspv_wrd_t	m_alias;

	/** the memo is live (the old ACLCUR_FLAG0_REG_TRACKED). */
	aclspv_bool_t	m_tracked;
} aclcur_vtrack_state_t;

/** read the memo of the tracker of c_reg. false when c_reg owns no storage or
 * nothing is tracked there. */
aclspv_bool_t	aclcur_reg_memo_get(
		aclspv_id_t		c_reg,
		aclcur_vtrack_state_t*	wr_out,
		h_aclspv_ctx_t		h_ctx);

/** write the memo of the tracker of c_reg. no-op when c_reg owns no storage. */
void		aclcur_reg_memo_set(
		aclspv_id_t		c_reg,
		const aclcur_vtrack_state_t*	rd_in,
		h_aclspv_ctx_t		h_ctx);

/** clear the memo of c_reg's tracker and of every sub-path of it. this is the
 * whole invalidation of a register: one subtree walk, replacing the ancestor +
 * descendant walk over the REGISTER graph. */
void		aclcur_reg_memo_clear(aclspv_id_t c_reg, h_aclspv_ctx_t h_ctx);

#endif
