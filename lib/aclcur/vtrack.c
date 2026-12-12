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

#include <aclmem.h>
#include <stdio.h>
#include "./vtrack.h"
#include "./common.h"
#include "./util.h"
#include "./idmap.h"
#include "./class.h"
#include "./reg.h"
#include "./common.h"

/** mint a tracker node under c_parent (0 for a root) and link it into the
 * parent's child list. returns the new tracker id, or 0 on failure.
 *
 * called ONLY from the register/view creation sites, never from a lookup: that
 * is what keeps aclcur_reg_tracker a pure field read. */
/** the first id of the tracker band: the top quarter of the id space. real
 * (emittable) ids grow from 1 upward and no module approaches 2^30 of them, so
 * the two bands cannot meet. a tracker id is therefore recognisable by range
 * alone, which is what keeps it out of every emitted-id comparison. */
#define	ACLCUR_VTRACK_ID_BASE	0x40000000u

/** append a tracker node with the given id, without claiming a RESERVED tail
 * and without counting as a block instruction. returns the id, or 0. */
static aclspv_id_t s_vtrack_append(aclspv_id_t c_id, h_aclspv_ctx_t h_ctx) {
	h_aclcur_t p;

	ae2f_ifezerr(h_ctx)
		return 0;

	ae2f_ifnezerr(s_aclmem_cgrow2(
				&h_ctx->m_cursors
				, h_ctx->m_num_cursor + 1u
				, sizeof(aclcur_t)
				, ACLSPV_COMPILE_ALLOC_FAILED
				))
		return 0;

	(void)++h_ctx->m_num_cursor;

	p = &s_get_buf(h_ctx)[h_ctx->m_num_cursor - 1u];
	aclmemzero(p, sizeof(*p));

	p->m_id		= c_id;
	p->m_class	= ACLCUR_VTRACK;

	if(aclcur_idmap_put(h_ctx, c_id, h_ctx->m_num_cursor - 1u))
		return 0;

	return c_id;
}

aclspv_id_t	aclcur_vtrack_mint(
		aclspv_id_t		c_parent,
		aclspv_wrd_t		c_step,
		aclspv_id_t		c_idx,
		h_aclspv_ctx_t	h_ctx) {
	aclspv_id_t id;
	h_aclcur_t p_new;

	/** draw from the TRACKER band: a tracker is never emitted, so it must
	 * not advance the emission id counter (that would shift every SPIR-V id
	 * after it and change output for nothing). */
	if(!h_ctx)
		return 0;

	if(!h_ctx->m_id_track)
		h_ctx->m_id_track = ACLCUR_VTRACK_ID_BASE;

	id = h_ctx->m_id_track++;

	/** a tracker is appended directly, NEVER through aclcur_cfg_node2:
	 * that function claims a pending ACLCUR_RESERVED tail (a real node
	 * awaiting configuration) and hands back ITS id, so minting a tracker
	 * through it steals the slot a real node was about to take — which is
	 * exactly one extra id consumed, and every emitted id after it shifts.
	 * it also counts the node as a block instruction. a tracker is neither a
	 * real node nor an instruction. */
	id = s_vtrack_append(id, h_ctx);

	if(!id)
		return 0;

	ae2f_ifezerr(p_new = aclcur_get_node(id, h_ctx))
		return 0;

	p_new->m_class			= ACLCUR_VTRACK;
	p_new->m_d.m_vtrack.m_parent	= c_parent;
	p_new->m_d.m_vtrack.m_step	= c_step;
	p_new->m_d.m_vtrack.m_id_idx	= c_idx;

	if(c_parent) {
		h_aclcur_t p_par = aclcur_get_node(c_parent, h_ctx);

		ae2f_ifezerr(p_par)
			return 0;

		p_new = aclcur_get_node(id, h_ctx);
		ae2f_ifezerr(p_new)
			return 0;

		p_new->m_d.m_vtrack.m_child_nxt = p_par->m_d.m_vtrack.m_child_head;

		ae2f_ifezerr(p_par = aclcur_get_node(c_parent, h_ctx))
			return 0;
		p_par->m_d.m_vtrack.m_child_head = id;
	}

	return id;
}

aclspv_id_t	aclcur_reg_tracker(aclspv_id_t c_reg, h_aclspv_ctx_t h_ctx) {
	const h_aclcur_t p = aclcur_get_node(c_reg, h_ctx);

	ae2f_ifezerr(p)
		return 0;

	ae2f_ifnezerr_strict(p->m_class != ACLCUR_REG)
		return 0;

	/** stamped at creation: a root for an owned register, the sub-tracker for
	 * a view. 0 for a ghost or a register that owns nothing. */
	return p->m_d.m_reg.m_id_tracker;
}

/** clear the memo of tracker c_track and of every tracker below it. this is
 * the whole invalidation of a storage object: one subtree walk over the
 * TRACKER tree, replacing the ancestor + descendant walk over the register
 * graph (see aclcur_reg_untrack). */
static void s_track_clear(aclspv_id_t c_track, h_aclspv_ctx_t h_ctx) {
	h_aclcur_t p = aclcur_get_node(c_track, h_ctx);
	aclspv_id_t c_child;

	ae2f_ifezerr(p)
		return;

	p->m_d.m_vtrack.m_tracked	= 0;
	p->m_d.m_vtrack.m_hidden	= 0;
	p->m_val			= 0;
	p->m_d.m_vtrack.m_mask		= 0;
	p->m_d.m_vtrack.m_lit.m_api_uintmax = 0;
	p->m_d.m_vtrack.m_alias		= h_ctx->m_gen_alias;

	c_child = p->m_d.m_vtrack.m_child_head;

	while(c_child) {
		aclspv_id_t nxt;

		ae2f_ifezerr(p = aclcur_get_node(c_child, h_ctx))
			return;

		nxt = p->m_d.m_vtrack.m_child_nxt;
		s_track_clear(c_child, h_ctx);
		c_child = nxt;
	}
}

void	aclcur_reg_memo_clear(aclspv_id_t c_reg, h_aclspv_ctx_t h_ctx) {
	aclspv_id_t c_track = aclcur_reg_tracker(c_reg, h_ctx);
	aclspv_wrd_t guard;

	if(!c_track)
		return;

	/** walk UP to the storage object's root tracker first. a write through a
	 * sub-view invalidates the AGGREGATE it belongs to as well: the object as
	 * a whole no longer matches memory, so every sub-view of it is stale, not
	 * just the written one. this is exactly what the old ancestor walk did,
	 * expressed once on the tree instead of once per register. */
	guard = h_ctx ? h_ctx->m_num_cursor : 0;
	for(;;) {
		h_aclcur_t p = aclcur_get_node(c_track, h_ctx);
		aclspv_id_t c_parent;

		if(!p || !guard--)
			break;

		c_parent = p->m_d.m_vtrack.m_parent;

		if(!c_parent)
			break;

		c_track = c_parent;
	}

	s_track_clear(c_track, h_ctx);
}

/* ================================================================== */
/* the memo accessors                                                   */
/* ================================================================== */

/** the tracker holding c_reg's memo, or 0. */
static aclspv_id_t s_track(aclspv_id_t c_reg, h_aclspv_ctx_t h_ctx) {
	return aclcur_reg_tracker(c_reg, h_ctx);
}

aclspv_id_t	aclcur_reg_memo_val(aclspv_id_t c_reg, h_aclspv_ctx_t h_ctx) {
	const h_aclcur_t p = aclcur_get_node(s_track(c_reg, h_ctx), h_ctx);

	return p ? p->m_val : 0;
}

aclspv_bool_t	aclcur_reg_memo_tracked(aclspv_id_t c_reg, h_aclspv_ctx_t h_ctx) {
	const h_aclcur_t p = aclcur_get_node(s_track(c_reg, h_ctx), h_ctx);

	return (aclspv_bool_t)(p && p->m_d.m_vtrack.m_tracked);
}

aclspv_wrd_t	aclcur_reg_memo_alias(aclspv_id_t c_reg, h_aclspv_ctx_t h_ctx) {
	const h_aclcur_t p = aclcur_get_node(s_track(c_reg, h_ctx), h_ctx);

	return p ? p->m_d.m_vtrack.m_alias : 0;
}

void	aclcur_reg_memo_track(
		aclspv_id_t	c_reg,
		aclspv_id_t	c_val,
		h_aclspv_ctx_t	h_ctx) {
	h_aclcur_t p = aclcur_get_node(s_track(c_reg, h_ctx), h_ctx);
	const aclspv_id_t c_var = aclcur_reg_var(c_reg, h_ctx);
	h_aclcur_t p_var;

	ae2f_ifezerr(p)
		return;

	p->m_val			= c_val;
	p->m_d.m_vtrack.m_tracked	= 1;

	p_var = c_var ? aclcur_get_node(c_var, h_ctx) : 0;

	ae2f_ifezerr(p = aclcur_get_node(s_track(c_reg, h_ctx), h_ctx))
		return;

	p->m_d.m_vtrack.m_gen		= p_var ? p_var->m_gen : 0;
	p->m_d.m_vtrack.m_alias		= h_ctx->m_gen_alias;
}

void	aclcur_reg_memo_untrack(aclspv_id_t c_reg, h_aclspv_ctx_t h_ctx) {
	h_aclcur_t p = aclcur_get_node(s_track(c_reg, h_ctx), h_ctx);

	ae2f_ifezerr(p)
		return;

	p->m_val			= 0;
	p->m_d.m_vtrack.m_tracked	= 0;
	p->m_d.m_vtrack.m_mask		= 0;
	p->m_d.m_vtrack.m_lit.m_api_uintmax = 0;
	p->m_d.m_vtrack.m_alias		= h_ctx ? h_ctx->m_gen_alias : 0;
}
