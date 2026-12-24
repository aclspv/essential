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

#include <acldef.h>
#include <acltrl/common.h>
#include "./vtrack/id.h"
#include "./reg/id.h"

/** the first id of the NON-EMITTED band: the top quarter of the id space. real
 * (emittable) ids grow from 1 upward and no module approaches 2^30 of them, so
 * the two bands cannot meet. a node drawn from here is therefore recognisable
 * by range alone, which is what keeps it out of every emitted-id comparison.
 *
 * BOTH non-emitted classes draw from this one counter — a value tracker and a
 * storage object (aclcur/box.h). the node's m_class says which it is, so a
 * second band would buy nothing and cost a second allocator to keep in step. */
#define	ACLCUR_VTRACK_ID_BASE	0x40000000u

/**
 * one node of the per-function cursor buffer.
 *
 * APPEND-ONLY. a node is only ever appended (aclcur_cfg_node2), at the end of
 * the buffer, and nothing is removed, moved or reordered afterwards. the two
 * things that look like shrinking are not:
 *
 *  - m_num_cursor is reset to 0 when a function's emission is bootstrapped
 *    (aclemit/root.c, aclemit/bodies.c) and aclcur_cfg_root then appends the
 *    root label as node 0. the buffer therefore describes ONE function, and an
 *    index is meaningless outside it.
 *  - m_num_skip / m_num_skip_prv are word counts over the EMITTED SPIR-V
 *    stream: they say how many words the next/previous node's instruction
 *    occupies, so a node whose instruction was dropped can be walked past. no
 *    node is deleted and no slot is reused.
 *
 * what that buys: the physical index is an immutable identity for the lifetime
 * of the function's cursor scope, and aclcur_get_node_idx() resolves one in
 * O(1) — where aclcur_get_node() has to scan for the id.
 *
 * two caveats, both load-bearing:
 *
 *  - a POINTER into the buffer (h_aclcur_t) is invalidated when the buffer
 *    grows, because growth reallocates it. only indices stay put; re-fetch by
 *    id/index after anything that may append (every aclcur_cfg_* call).
 *  - a node appended for a RESERVED id is claimed later: aclcur_cfg_node2 hands
 *    back the id of a node still classified ACLCUR_RESERVED and the caller
 *    then configures it. so an index means one node only from the moment its
 *    class is set — do not stamp an identity onto a slot that is still
 *    reserved.
 *
 * node 0 is always the root label, so no register is ever at index 0.
 * */
/** the payload of an ACLCUR_VTRACK node: one storage object's memoized value,
 * and the sub-path tree below it. see aclcur/vtrack.h.
 *
 * INVARIANT: only a tracker carries this. a register (owned or view) carries
 * no memo of its own — an owned register views the root tracker, a view
 * register reaches a sub-tracker through its own chain. */
typedef struct aclcur_vtrack {
	/** the tracker this one is a sub-path of; 0 for a root. */
	aclcur_vtrackid_t	m_parent;

	/** head of the child-tracker list (one per sub-path) and the next
	 * sibling. mirrors the register graph's m_id_child_head shape, because
	 * the tracker tree IS its memoization counterpart. */
	aclcur_vtrackid_t	m_child_head;
	aclcur_vtrackid_t	m_child_nxt;

	/** the path hop this tracker represents relative to m_parent: the same
	 * (m_step, m_id_idx) pair an ALIAS2 view register carries. */
	aclspv_wrd_t	m_step;
	aclspv_vid_t	m_id_idx;

	/** the memo: the tracked VALUE and its literal fold. the value is the
	 * node's own m_val (set by the memo accessors); the literal state lives
	 * here so a register carries NO cache of its own — every value fact about
	 * a register is reached through its tracker node. */
	acltrl_t	m_lit;
	aclspv_wrd_t	m_mask;
	aclspv_wrd_t	m_gen;
	aclspv_wrd_t	m_alias;
	aclspv_bool_t	m_tracked;

	/** the memo was taken but a write through an alias this compiler cannot
	 * name may have landed in it: the next read must go to memory.
	 *
	 * NOTE: no setter exists yet — the field is cleared by every memo_clear and
	 * never raised, so it is currently inert. the read path implements the same
	 * decision through m_alias vs h_ctx->m_gen_alias instead. kept as the
	 * intended home for that decision; remove it if it is still unset when the
	 * next simplification pass lands. */
	aclspv_bool_t	m_hidden;
} aclcur_vtrack_t;

/** mint a tracker node under c_parent (0 for a storage object's root) and link
 * it into the parent's child list. called ONLY from the register/view creation
 * sites. */
aclcur_vtrackid_t	aclcur_vtrack_mint(
		aclcur_vtrackid_t	c_parent,
		aclspv_wrd_t		c_step,
		aclspv_vid_t		c_idx,
		h_aclspv_ctx_t	h_ctx);

/** the tracker of c_reg's value, or 0 when the register owns no storage.
 *
 * resolves c_reg to its OWNER (a view names the owner, never a tracker), then
 * returns the owner's root tracker, then walks the sub-path the register's own
 * chain describes. the returned tracker is the one whose memo describes THIS
 * register's value. */
aclcur_vtrackid_t	aclcur_reg_tracker(aclcur_regid_t c_reg, h_aclspv_ctx_t h_ctx);

/** read the memoized VALUE of c_reg (0 when nothing is tracked). a view reads
 * its owner's tracker, then the sub-tracker its chain names — never a tracker
 * of its own. */
aclspv_vid_t	aclcur_reg_memo_val(aclcur_regid_t c_reg, h_aclspv_ctx_t h_ctx);

/** is c_reg's memo live (the old ACLCUR_FLAG0_REG_TRACKED, read through the
 * tracker)? */
aclspv_bool_t	aclcur_reg_memo_tracked(aclcur_regid_t c_reg, h_aclspv_ctx_t h_ctx);

/** the alias watermark the memo was taken at. */
aclspv_wrd_t	aclcur_reg_memo_alias(aclcur_regid_t c_reg, h_aclspv_ctx_t h_ctx);

/** record value c_val in c_reg's tracker as tracked, at the current var
 * generation and alias watermark. c_lit / c_mask are the literal fold the
 * value is known to stand for (0 / ACLTRL_RT when none). */
void		aclcur_reg_memo_track(
		aclcur_regid_t	c_reg,
		aclspv_vid_t	c_val,
		acltrl_t	c_lit,
		aclspv_wrd_t	c_mask,
		h_aclspv_ctx_t	h_ctx);

/** the literal state of c_reg's memo, read through its tracker node. */
acltrl_t	aclcur_reg_memo_lit(aclcur_regid_t c_reg, h_aclspv_ctx_t h_ctx);
aclspv_wrd_t	aclcur_reg_memo_mask(aclcur_regid_t c_reg, h_aclspv_ctx_t h_ctx);

/** record only the literal state of c_reg's memo (the mask/literal a store or
 * a read leaves behind), leaving value / generations alone. */
void		aclcur_reg_memo_set_lit(
		aclcur_regid_t	c_reg,
		acltrl_t	c_lit,
		aclspv_wrd_t	c_mask,
		h_aclspv_ctx_t	h_ctx);

/** record c_reg's memo as untracked (value 0). */
void		aclcur_reg_memo_untrack(aclcur_regid_t c_reg, h_aclspv_ctx_t h_ctx);

/** the state a tracker memoizes. these were the aclcur_t fields a register
 * used to carry directly. */
typedef struct aclcur_vtrack_state {
	/** the tracked value id (0 when nothing is tracked). */
	aclspv_vid_t	m_val;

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
		aclcur_regid_t		c_reg,
		aclcur_vtrack_state_t*	wr_out,
		h_aclspv_ctx_t		h_ctx);

/** write the memo of the tracker of c_reg. no-op when c_reg owns no storage. */
void		aclcur_reg_memo_set(
		aclcur_regid_t		c_reg,
		const aclcur_vtrack_state_t*	rd_in,
		h_aclspv_ctx_t		h_ctx);

/** clear the memo of c_reg's tracker and of every sub-path of it. this is the
 * whole invalidation of a register: one subtree walk, replacing the ancestor +
 * descendant walk over the REGISTER graph. */
void		aclcur_reg_memo_clear(aclcur_regid_t c_reg, h_aclspv_ctx_t h_ctx);

#endif
