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

#include "./vtrack.h"
#include "./common.h"
#include "./class.h"
#include "./reg.h"

/** mint a tracker node under c_parent (0 for a root) and link it into the
 * parent's child list. returns the new tracker id, or 0 on failure.
 *
 * called ONLY from the register/view creation sites, never from a lookup: that
 * is what keeps aclcur_reg_tracker a pure field read. */
aclcur_vtrackid_t	aclcur_vtrack_mint(
		aclcur_vtrackid_t	c_parent,
		aclspv_wrd_t		c_step,
		aclspv_vid_t		c_idx,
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

	/** appended through the cfg_node_vtrack sibling of aclcur_cfg_node2:
	 * full block bookkeeping — the tracker is stamped m_lbl and counted in
	 * the open block's m_nop, so every block-tail computation (the SSA
	 * loop-carry, lbl/dfs, lbl/reach, ra/live) still lands on the real
	 * terminator — minus the two things cfg_node2 would get wrong here:
	 * its RESERVED-tail claim would hand back a pending real node's id,
	 * ignoring the band and shifting every emitted id after it, and its
	 * newid draw is not wanted. the sibling takes a fresh slot with the
	 * band id and nothing else differs. */
	id = aclcur_cfg_node_vtrack(id, h_ctx);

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

aclcur_vtrackid_t	aclcur_reg_tracker(aclcur_regid_t c_reg, h_aclspv_ctx_t h_ctx) {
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
static void s_track_clear(aclcur_vtrackid_t c_track, h_aclspv_ctx_t h_ctx) {
	h_aclcur_t p = aclcur_get_node(c_track, h_ctx);
	aclcur_vtrackid_t c_child;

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
		aclcur_vtrackid_t nxt;

		ae2f_ifezerr(p = aclcur_get_node(c_child, h_ctx))
			return;

		nxt = p->m_d.m_vtrack.m_child_nxt;
		s_track_clear(c_child, h_ctx);
		c_child = nxt;
	}
}

void	aclcur_reg_memo_clear(aclcur_regid_t c_reg, h_aclspv_ctx_t h_ctx) {
	aclcur_vtrackid_t c_track = aclcur_reg_tracker(c_reg, h_ctx);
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
		aclcur_vtrackid_t c_parent;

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
static aclcur_vtrackid_t s_track(aclcur_regid_t c_reg, h_aclspv_ctx_t h_ctx) {
	return aclcur_reg_tracker(c_reg, h_ctx);
}

aclspv_vid_t	aclcur_reg_memo_val(aclcur_regid_t c_reg, h_aclspv_ctx_t h_ctx) {
	const h_aclcur_t p = aclcur_get_node(s_track(c_reg, h_ctx), h_ctx);

	return p ? p->m_val : 0;
}

aclspv_bool_t	aclcur_reg_memo_tracked(aclcur_regid_t c_reg, h_aclspv_ctx_t h_ctx) {
	const h_aclcur_t p = aclcur_get_node(s_track(c_reg, h_ctx), h_ctx);

	return (aclspv_bool_t)(p && p->m_d.m_vtrack.m_tracked);
}

aclspv_wrd_t	aclcur_reg_memo_alias(aclcur_regid_t c_reg, h_aclspv_ctx_t h_ctx) {
	const h_aclcur_t p = aclcur_get_node(s_track(c_reg, h_ctx), h_ctx);

	return p ? p->m_d.m_vtrack.m_alias : 0;
}

acltrl_t	aclcur_reg_memo_lit(aclcur_regid_t c_reg, h_aclspv_ctx_t h_ctx) {
	acltrl_t r;
	const h_aclcur_t p = aclcur_get_node(s_track(c_reg, h_ctx), h_ctx);

	r.m_api_uintmax = 0;

	return p ? p->m_d.m_vtrack.m_lit : r;
}

aclspv_wrd_t	aclcur_reg_memo_mask(aclcur_regid_t c_reg, h_aclspv_ctx_t h_ctx) {
	const h_aclcur_t p = aclcur_get_node(s_track(c_reg, h_ctx), h_ctx);

	return p ? p->m_d.m_vtrack.m_mask : 0;
}

void	aclcur_reg_memo_set_lit(
		aclcur_regid_t	c_reg,
		acltrl_t	c_lit,
		aclspv_wrd_t	c_mask,
		h_aclspv_ctx_t	h_ctx) {
	h_aclcur_t p = aclcur_get_node(s_track(c_reg, h_ctx), h_ctx);

	ae2f_ifezerr(p)
		return;

	p->m_d.m_vtrack.m_lit	= c_lit;
	p->m_d.m_vtrack.m_mask	= c_mask;
}

void	aclcur_reg_memo_track(
		aclcur_regid_t	c_reg,
		aclspv_vid_t	c_val,
		acltrl_t	c_lit,
		aclspv_wrd_t	c_mask,
		h_aclspv_ctx_t	h_ctx) {
	h_aclcur_t p = aclcur_get_node(s_track(c_reg, h_ctx), h_ctx);
	const aclspv_vid_t c_var = aclcur_reg_var(c_reg, h_ctx);
	h_aclcur_t p_var;

	ae2f_ifezerr(p)
		return;

	p->m_val			= c_val;
	p->m_d.m_vtrack.m_tracked	= 1;
	p->m_d.m_vtrack.m_lit		= c_lit;
	p->m_d.m_vtrack.m_mask		= c_mask;

	p_var = c_var ? aclcur_get_node(c_var, h_ctx) : 0;

	ae2f_ifezerr(p = aclcur_get_node(s_track(c_reg, h_ctx), h_ctx))
		return;

	/** the generation belongs to the OBJECT a write lands in, so it is read
	 * from the var's box; the generation lives on the box only. */
	{
		const aclcur_box_t* ae2f_restrict p_box = p_var
			? aclcur_box_at(p_var->m_d.m_reg.m_id_box, h_ctx)
			: 0;

		p->m_d.m_vtrack.m_gen	= p_box ? p_box->m_gen : 0;
	}
	p->m_d.m_vtrack.m_alias		= h_ctx->m_gen_alias;
}

void	aclcur_reg_memo_untrack(aclcur_regid_t c_reg, h_aclspv_ctx_t h_ctx) {
	h_aclcur_t p = aclcur_get_node(s_track(c_reg, h_ctx), h_ctx);

	ae2f_ifezerr(p)
		return;

	p->m_val			= 0;
	p->m_d.m_vtrack.m_tracked	= 0;
	p->m_d.m_vtrack.m_mask		= 0;
	p->m_d.m_vtrack.m_lit.m_api_uintmax = 0;
	p->m_d.m_vtrack.m_alias		= h_ctx ? h_ctx->m_gen_alias : 0;
}
