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

/** @file aclcur/box.c
 * the storage-object node: creation, lookup, and the register -> box edge.
 *
 * see aclcur/box.h for why the owning half of a register is a node of its own.
 * this file owns the ONE append path and the ONE lookup, so no caller has to
 * know how a box is addressed.
 * */

#include "./box.h"
#include "./common.h"
#include "./idmap.h"
#include "./class.h"
#include "./reg.h"
#include "./util.h"
#include "./vtrack.h"

#include <aclmem.h>

/** the first id of the box band, immediately above the tracker band's base.
 * a box is never emitted, so it must not draw from the emission counter.
 *
 * the bands are kept apart by RANGE alone: the tracker band starts at
 * ACLCUR_VTRACK_ID_BASE (0x40000000) and grows upward, and no module
 * approaches that many nodes, so a single shared band with a per-class
 * discriminator is unnecessary — the node's m_class already says which it is.
 * a box therefore draws from the same counter as a tracker: both are
 * non-emitted, and interleaving them keeps one monotonic source. */
aclcur_boxid_t	aclcur_cfg_node_box(aclcur_boxid_t c_id, h_aclspv_ctx_t h_ctx) {
	ae2f_ifezerr(h_ctx)
		return 0;

	ae2f_ifezerr(s_get_buf(h_ctx))
		return 0;

	ae2f_ifnezerr(s_aclmem_cgrow2(
				&h_ctx->m_cursors
				, ++h_ctx->m_num_cursor
				, sizeof(aclcur_t)
				, ACLSPV_COMPILE_ALLOC_FAILED
				)) return 0;

	{
		const h_aclcur_t p = &s_get_buf(h_ctx)[h_ctx->m_num_cursor - 1];
		aclmemzero(p, sizeof(*p));

		if(h_ctx->m_num_cursor > 1) {
			const h_aclcur_t p_prv = &p[-1];
			p->m_depth = p_prv->m_depth;
		}

		/** skip bookkeeping, byte-identical to aclcur_cfg_node_vtrack: a box
		 * adds nothing to any skip run, and the walk is kept identical so the
		 * two append bodies cannot drift. */
		if(h_ctx->m_num_cursor > 1) {
			h_aclcur_t p1 = &p[-1];
			p->m_num_skip_prv = 0;
			p1 = &p1[-p1->m_num_skip_prv - 1];
			for(; p1 < p; ++p1) {
				p1->m_num_skip += 0;
			}
		}
	}

	/** BLOCK BOOKKEEPING, like a tracker and for the same load-bearing reason:
	 * every block-tail computation is an offset from the label node
	 * (p_lbl[m_nop - 1] — lbl/dfs.c, lbl/reach.c, load.c, the SSA loop-carry),
	 * so a node sitting in a block without being counted shifts every tail
	 * after it by one and the phi machinery reads the wrong node as the
	 * terminator.
	 *
	 * the difference from a tracker is only that a box may be created when NO
	 * label is open — an object is not owned by the block it happens to be
	 * declared in, and a global has no block at all. so the count happens
	 * whenever a label is open, and the append is otherwise a plain tail. */
	{
		h_aclcur_t p_lbl_cur = aclcur_get_lbl_cur1(h_ctx);
		h_aclcur_t p = &s_get_buf(h_ctx)[h_ctx->m_num_cursor - 1];

		unless(p_lbl_cur)
			p_lbl_cur = aclcur_get_lbl_last1(h_ctx);

		p->m_id = c_id;

		/** no open block yet (a module-scope object): the box is not a block
		 * member and contributes to no extent. */
		if(p_lbl_cur && p != p_lbl_cur) {
			++p_lbl_cur->m_d.m_lbl.m_nop;
			p->m_lbl = p_lbl_cur->m_id;
		} else {
			p->m_lbl = 0;
		}

		if(aclcur_idmap_put(h_ctx, c_id, h_ctx->m_num_cursor - 1))
			return 0;

		return c_id;
	}
}

aclcur_idx_t	aclcur_box_mint(
		aclspv_wrd_t		c_kind,
		aclspv_wrd_t		c_storage_class,
		aclspv_bool_t		c_scoped,
		h_aclspv_ctx_t		h_ctx) {
	aclspv_id_t	id;
	aclcur_idx_t	idx;
	h_aclcur_t	p;

	if(!h_ctx)
		return ACLCUR_IDX_INVAL;

	/** draw from the non-emitted band, exactly as a tracker does. */
	if(!h_ctx->m_id_track)
		h_ctx->m_id_track = ACLCUR_VTRACK_ID_BASE;

	id = h_ctx->m_id_track++;

	ae2f_ifezerr(id = aclcur_cfg_node_box(id, h_ctx))
		return ACLCUR_IDX_INVAL;

	idx = aclcur_idx_of(id, h_ctx);

	ae2f_ifnezerr_strict(idx == ACLCUR_IDX_INVAL)
		return ACLCUR_IDX_INVAL;

	ae2f_ifezerr(p = aclcur_get_node_idx(idx, h_ctx))
		return ACLCUR_IDX_INVAL;

	p->m_class				= ACLCUR_BOX;
	p->m_d.m_box.m_kind			= c_kind;
	p->m_d.m_box.m_storage_class		= c_storage_class;
	p->m_d.m_box.m_bind_set			= ACLCUR_BOX_BIND_NONE;
	p->m_d.m_box.m_bind_idx			= ACLCUR_BOX_BIND_NONE;
	p->m_d.m_box.m_idx_entp_cnt		= ACLCUR_BOX_BIND_NONE;

	if(c_scoped)
		p->m_flag0 |= aclcur_flag0_box(ACLCUR_FLAG0_BOX_SCOPED);

	/** the root tracker of the object. minted here, so aclcur_reg_tracker is a
	 * field read everywhere else. the mint allocates, so the box is re-fetched
	 * before its id is stored. */
	{
		const aclcur_vtrackid_t c_track = aclcur_vtrack_mint(0, 0, 0, h_ctx);

		ae2f_ifezerr(p = aclcur_get_node_idx(idx, h_ctx))
			return ACLCUR_IDX_INVAL;

		p->m_d.m_box.m_id_tracker = c_track;
	}

	return idx;
}

aclcur_box_t*	aclcur_box_at(
		aclcur_idx_t			c_idx,
		const x_aclspv_ctx* ae2f_restrict	h_ctx) {
	h_aclcur_t p;

	if(c_idx == ACLCUR_IDX_INVAL)
		return 0;

	ae2f_ifezerr(p = aclcur_get_node_idx(c_idx, h_ctx))
		return 0;

	if(p->m_class != ACLCUR_BOX)
		return 0;

	return &p->m_d.m_box;
}

aclcur_box_t*	aclcur_reg_box(
		aclcur_regid_t			c_reg,
		const x_aclspv_ctx* ae2f_restrict	h_ctx) {
	const h_aclcur_t p = aclcur_get_node(c_reg, h_ctx);

	ae2f_ifezerr(p)
		return 0;

	if(p->m_class != ACLCUR_REG)
		return 0;

	return aclcur_box_at(p->m_d.m_reg.m_id_box, h_ctx);
}

aclcur_t*	aclcur_reg_boxnode(
		aclcur_regid_t			c_reg,
		const x_aclspv_ctx* ae2f_restrict	h_ctx) {
	const h_aclcur_t p = aclcur_get_node(c_reg, h_ctx);
	aclcur_idx_t c_idx;

	if(!p || p->m_class != ACLCUR_REG)
		return 0;

	c_idx = p->m_d.m_reg.m_id_box;

	if(c_idx == ACLCUR_IDX_INVAL)
		return 0;

	/** the flags live on the box NODE, so hand back the node itself. */
	{
		h_aclcur_t p_box = aclcur_get_node_idx(c_idx, h_ctx);

		return (p_box && p_box->m_class == ACLCUR_BOX) ? p_box : 0;
	}
}

void	aclcur_reg_box_alloc(aclcur_regid_t c_reg, h_aclspv_ctx_t h_ctx) {
	h_aclcur_t p_box = aclcur_reg_boxnode(c_reg, h_ctx);

	if(p_box) {
		if(p_box->m_class != ACLCUR_BOX)
			return;

		p_box->m_flag0 |= aclcur_flag0_box(ACLCUR_FLAG0_BOX_ALLOCATED);
		return;
	}

	/** no box: the register projects nothing of its own (an alias, a ghost, a
	 * parameter). keep the request on the register so the caller never has to
	 * ask which kind it is holding. */
	{
		h_aclcur_t p = aclcur_get_node(c_reg, h_ctx);

		if(p && p->m_class == ACLCUR_REG)
			p->m_flag0 |= aclcur_flag0_reg(ACLCUR_FLAG0_REG_ALLOCATED);
	}
}

aclspv_bool_t	aclcur_reg_box_allocated(
		aclcur_regid_t			c_reg,
		const x_aclspv_ctx* ae2f_restrict	h_ctx) {
	const h_aclcur_t p_box = aclcur_reg_boxnode(c_reg, h_ctx);

	if(p_box && p_box->m_class == ACLCUR_BOX)
		return (aclspv_bool_t)((p_box->m_flag0
				& aclcur_flag0_box(ACLCUR_FLAG0_BOX_ALLOCATED)) != 0);

	/** the fallback above: a register owning no box carries its own request. */
	{
		const h_aclcur_t p = aclcur_get_node(c_reg, h_ctx);

		if(p && p->m_class == ACLCUR_REG)
			return (aclspv_bool_t)((p->m_flag0
					& aclcur_flag0_reg(ACLCUR_FLAG0_REG_ALLOCATED)) != 0);
	}

	return 0;
}

void	aclcur_reg_box_scoped_clear(aclcur_regid_t c_reg, h_aclspv_ctx_t h_ctx) {
	h_aclcur_t p_box = aclcur_reg_boxnode(c_reg, h_ctx);

	/** SCOPED lives on the object only. a register projecting no box owns no
	 * value that SSA can serve, which is the same answer an absent SCOPED bit
	 * gives — so there is nothing to clear and no register-side copy to keep
	 * in step. */
	aclcur_reg_box_clr(c_reg, aclcur_flag0_box(ACLCUR_FLAG0_BOX_SCOPED), h_ctx);
	(void)p_box;
}

aclspv_vid_t	aclcur_reg_box_var(
		aclcur_regid_t			c_reg,
		const x_aclspv_ctx* ae2f_restrict	h_ctx) {
	h_aclcur_t p_box = aclcur_reg_boxnode(c_reg, h_ctx);

	if(!p_box)
		return 0;

	return p_box->m_d.m_box.m_id_var;
}

aclspv_bool_t	aclcur_reg_box_var_resolved(
		aclcur_regid_t			c_reg,
		const x_aclspv_ctx* ae2f_restrict	h_ctx) {
	const h_aclcur_t p_box = aclcur_reg_boxnode(c_reg, h_ctx);

	if(!p_box)
		return 0;

	return (aclspv_bool_t)((p_box->m_flag0
			& aclcur_flag0_box(ACLCUR_FLAG0_BOX_VAR_RESOLVED)) != 0);
}

void	aclcur_reg_box_var_set(
		aclcur_regid_t	c_reg,
		aclspv_vid_t	c_var,
		h_aclspv_ctx_t	h_ctx) {
	h_aclcur_t p_box = aclcur_reg_boxnode(c_reg, h_ctx);

	if(!p_box)
		return;

	p_box->m_flag0 |= aclcur_flag0_box(ACLCUR_FLAG0_BOX_VAR_RESOLVED);
	p_box->m_d.m_box.m_id_var = c_var;
}

aclspv_bool_t	aclcur_reg_box_scoped(
		aclcur_regid_t			c_reg,
		const x_aclspv_ctx* ae2f_restrict	h_ctx) {
	const h_aclcur_t p_box = aclcur_reg_boxnode(c_reg, h_ctx);

	if(!p_box)
		return 0;

	return (aclspv_bool_t)((p_box->m_flag0
			& aclcur_flag0_box(ACLCUR_FLAG0_BOX_SCOPED)) != 0);
}

aclspv_wrd_t	aclcur_reg_box_kind(
		aclcur_regid_t			c_reg,
		const x_aclspv_ctx* ae2f_restrict	h_ctx) {
	const aclcur_box_t* p_box = aclcur_reg_box(c_reg, h_ctx);

	return p_box ? p_box->m_kind : ACLCUR_BOX_KIND_NONE;
}

aclspv_bool_t	aclcur_reg_box_has(
		aclcur_regid_t			c_reg,
		aclspv_wrd_t			c_flag,
		const x_aclspv_ctx* ae2f_restrict	h_ctx) {
	const h_aclcur_t p_box = aclcur_reg_boxnode(c_reg, h_ctx);

	if(!p_box)
		return 0;

	return (aclspv_bool_t)((p_box->m_flag0 & c_flag) != 0);
}

void	aclcur_reg_box_set(aclcur_regid_t c_reg, aclspv_wrd_t c_flag, h_aclspv_ctx_t h_ctx) {
	h_aclcur_t p_box = aclcur_reg_boxnode(c_reg, h_ctx);

	if(p_box)
		p_box->m_flag0 |= c_flag;
}

void	aclcur_reg_box_clr(aclcur_regid_t c_reg, aclspv_wrd_t c_flag, h_aclspv_ctx_t h_ctx) {
	h_aclcur_t p_box = aclcur_reg_boxnode(c_reg, h_ctx);

	if(p_box)
		p_box->m_flag0 &= (aclspv_wrd_t)~c_flag;
}

void	aclcur_reg_box_reclass(aclcur_regid_t c_reg, aclspv_wrd_t c_kind, h_aclspv_ctx_t h_ctx) {
	h_aclcur_t p_box = aclcur_reg_boxnode(c_reg, h_ctx);

	if(!p_box)
		return;

	p_box->m_d.m_box.m_kind = c_kind;
}

aclspv_vid_t	aclcur_reg_box_ptee(
		aclcur_regid_t			c_reg,
		const x_aclspv_ctx* ae2f_restrict	h_ctx) {
	const h_aclcur_t p_box = aclcur_reg_boxnode(c_reg, h_ctx);

	if(!p_box)
		return 0;

	return p_box->m_d.m_box.m_id_ptee;
}

aclspv_bool_t	aclcur_reg_box_ptee_recorded(
		aclcur_regid_t			c_reg,
		const x_aclspv_ctx* ae2f_restrict	h_ctx) {
	const h_aclcur_t p_box = aclcur_reg_boxnode(c_reg, h_ctx);

	if(!p_box)
		return 0;

	return (aclspv_bool_t)((p_box->m_flag0
			& aclcur_flag0_box(ACLCUR_FLAG0_BOX_PTR_VAR)) != 0);
}

void	aclcur_reg_box_ptee_set(aclcur_regid_t c_reg, aclspv_vid_t c_ptee, h_aclspv_ctx_t h_ctx) {
	h_aclcur_t p_box = aclcur_reg_boxnode(c_reg, h_ctx);

	if(!p_box)
		return;

	if(p_box->m_flag0 & aclcur_flag0_box(ACLCUR_FLAG0_BOX_PTR_VAR)) {
		/** one field cannot hold a set: a second answer retires the record
		 * (and so does the same object being stored again — it stays). */
		if(p_box->m_d.m_box.m_id_ptee != c_ptee)
			p_box->m_d.m_box.m_id_ptee = 0;

		return;
	}

	p_box->m_flag0 |= aclcur_flag0_box(ACLCUR_FLAG0_BOX_PTR_VAR);
	p_box->m_d.m_box.m_id_ptee = c_ptee;
}

aclcur_boxaddrid_t	aclcur_reg_box_addr(
		aclcur_regid_t			c_reg,
		const x_aclspv_ctx* ae2f_restrict	h_ctx) {
	const aclcur_box_t* p_box = aclcur_reg_box(c_reg, h_ctx);

	return p_box ? p_box->m_id_addr : 0;
}

void	aclcur_reg_box_addr_set(aclcur_regid_t c_reg, aclcur_boxaddrid_t c_addr, h_aclspv_ctx_t h_ctx) {
	h_aclcur_t p_box = aclcur_reg_boxnode(c_reg, h_ctx);

	if(p_box)
		p_box->m_d.m_box.m_id_addr = c_addr;
}

aclcur_idx_t	aclcur_box_of_addr(aclcur_boxaddrid_t c_addr, const x_aclspv_ctx* ae2f_restrict h_ctx) {
	aclspv_wrd_t i;
	const aclspv_wrd_t c_n = h_ctx ? h_ctx->m_num_cursor : 0;

	if(!c_addr)
		return ACLCUR_IDX_INVAL;

	/** reversed: a later object shadows an earlier one naming the same address,
	 * which is what the register-order scan did before. */
	for(i = c_n; i --> 0; ) {
		const h_aclcur_t p = aclcur_get_node_idx(i, h_ctx);

		if(!p || p->m_class != ACLCUR_BOX)
			continue;

		if(p->m_d.m_box.m_id_addr == c_addr)
			return (aclcur_idx_t)i;
	}

	return ACLCUR_IDX_INVAL;
}

aclcur_regid_t	aclcur_box_reg(aclcur_idx_t c_idx, h_aclspv_ctx_t h_ctx) {
	aclspv_wrd_t i;
	h_aclcur_t p_box;
	aclcur_regid_t c_any = 0;

	if(c_idx == ACLCUR_IDX_INVAL)
		return 0;

	ae2f_ifezerr(p_box = aclcur_get_node_idx(c_idx, h_ctx))
		return 0;

	if(p_box->m_class != ACLCUR_BOX)
		return 0;

	/** the box links its registers only through their m_id_box, so a scan is
	 * needed to find one; the owning one wins, as before. */
	for(i = 0; i < h_ctx->m_num_cursor; ++i) {
		const h_aclcur_t p = aclcur_get_node_idx(i, h_ctx);

		if(!p || p->m_class != ACLCUR_REG)
			continue;

		if(p->m_d.m_reg.m_id_box != c_idx)
			continue;

		if(aclcur_reg_owns_storage(p->m_id, h_ctx))
			return p->m_id;

		if(!c_any)
			c_any = p->m_id;
	}

	return c_any;
}

void	aclcur_reg_box_addr_value_set(aclcur_regid_t c_reg, aclcur_boxaddrid_t c_addr, h_aclspv_ctx_t h_ctx) {
	h_aclcur_t p_box = aclcur_reg_boxnode(c_reg, h_ctx);

	if(!p_box)
		return;

	p_box->m_d.m_box.m_id_addr = c_addr;
	p_box->m_flag0 |= aclcur_flag0_box(ACLCUR_FLAG0_BOX_ADDR_VALUE);
}

aclspv_bool_t	aclcur_reg_box_addr_value(
		aclcur_regid_t			c_reg,
		const x_aclspv_ctx* ae2f_restrict	h_ctx) {
	const h_aclcur_t p_box = aclcur_reg_boxnode(c_reg, h_ctx);

	if(!p_box)
		return 0;

	return (aclspv_bool_t)((p_box->m_flag0
			& aclcur_flag0_box(ACLCUR_FLAG0_BOX_ADDR_VALUE)) != 0);
}
