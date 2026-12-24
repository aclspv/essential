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

#include "./reg.h"
#include "./vtrack.h"

#include <aclemit/inline.h>
#include "./util.h"


ae2f_ccpure aclcur_regid_t	aclcur_reg_resolve(aclcur_regid_t c_reg, h_aclspv_ctx_t h_ctx) {
	const h_aclcur_t p = aclcur_get_node(c_reg, h_ctx);

	ae2f_ifezerr(c_reg) return 0;
	ae2f_ifezerr(p) return 0;

	if(p->m_class != ACLCUR_REG)
		return 0;

	/** A REGISTER IS ITS OWN OPERATION SUBJECT. there is no alias chain to
	 * follow: a register that projects nothing of its own (m_id_box ==
	 * ACLCUR_IDX_INVAL) is still the operand its LOAD / STORE names, and a
	 * register that projects an object projects it directly.
	 *
	 * the former ACLCUR_FLAG0_REG_ALIAS was never set anywhere in the tree, so
	 * this walk was already the identity; the flag is gone and the contract is
	 * now stated instead of encoded. */
	return c_reg;
}

aclspv_vid_t	aclcur_reg_addr(aclcur_regid_t c_reg, h_aclspv_ctx_t h_ctx) {
	h_aclcur_t p;

	c_reg = aclcur_reg_resolve(c_reg, h_ctx);
	ae2f_ifezerr(c_reg) 		return 0;
	ae2f_ifezerr(p = aclcur_get_node(c_reg, h_ctx))
		return 0;

	ae2f_ifezerr(p->m_d.m_reg.m_in.m_addr)
		return 0;

	return p->m_d.m_reg.m_in.m_addr(c_reg, h_ctx);
}

#include <ae2f/Cxx/Constexpr.h>

aclconst_specsz	aclcur_reg_size(aclcur_regid_t c_reg, h_aclspv_ctx_t h_ctx) {
	ae2f_constexpr aclconst_specsz ZER = {0, };
	h_aclcur_t p;

	c_reg = aclcur_reg_resolve(c_reg, h_ctx);
	ae2f_ifezerr(c_reg)		return ZER;
	ae2f_ifezerr(p = aclcur_get_node(c_reg, h_ctx))
		return ZER;

	ae2f_ifezerr(p->m_d.m_reg.m_in.m_size)
		return ZER;

	return p->m_d.m_reg.m_in.m_size(c_reg, h_ctx);
}

aclspv_vid_t	aclcur_reg_base(aclcur_regid_t c_reg, h_aclspv_ctx_t h_ctx) {
	h_aclcur_t p;

	ae2f_ifezerr(p = aclcur_get_node(c_reg, h_ctx))
		return 0;
	ae2f_ifnezerr_strict(p->m_class != ACLCUR_REG)
		return 0;

	/** the OBJECT's address — never m_id, that is the node's identity. */
	return aclcur_reg_box_addr(c_reg, h_ctx);
}

aclspv_bool_t	aclcur_reg_owns_storage(aclcur_regid_t c_reg, h_aclspv_ctx_t h_ctx) {
	const h_aclcur_t p = aclcur_get_node(c_reg, h_ctx);

	ae2f_ifezerr(p)
		return 0;

	ae2f_ifnezerr_strict(p->m_class != ACLCUR_REG)
		return 0;

	/** ownership is the OBJECT's kind, asked once: a parameter holds an SSA
	 * value rather than storage, a DEREF view names storage a pointer VALUE
	 * points at, and a view projects its parent's object rather than one of
	 * its own. what is left is an owned variable. */
	return (aclspv_bool_t)(aclcur_reg_box_kind(c_reg, h_ctx)
			== (aclspv_wrd_t)ACLCUR_BOX_KIND_VAR);
}

aclspv_bool_t	aclcur_reg_needs_memory(aclcur_regid_t c_reg, h_aclspv_ctx_t h_ctx) {
	const aclspv_vid_t c_var = aclcur_reg_var(c_reg, h_ctx);
	h_aclcur_t p;

	/** names no var: assume memory, the safe answer. */
	ae2f_ifezerr(c_var)
		return 1;
	ae2f_ifezerr(p = aclcur_get_node(c_var, h_ctx))
		return 1;

	if(p->m_class != ACLCUR_REG)
		return 1;

	/** a POINTER-typed register whose value the function owns lives in SSA and
	 * nothing else: no OpVariable may hold a `ptr<Function, T>` under Logical
	 * addressing, and a chain over the value needs no storage either. */
	{
		const aclty_t* ae2f_restrict p_ty_var
			= aclty_find(p->m_ty, h_ctx);

		if(p_ty_var && p_ty_var->m_class == ACLTY_PTR
				&& aclcur_reg_box_scoped(c_var, h_ctx))
			return 0;
	}

	/** the VAR decides whether it must exist in memory, not any view of it:
	 * a non-SCOPED root is observable outside the SSA scope, an ALLOCATED one
	 * had its address taken, and a slice-local register lives inside an
	 * inlined body's single-iteration loop (its value returns on that loop's
	 * own back edge, so memory holds it). any of these forces the store to
	 * emit its OpStore. */
	return (aclspv_bool_t)(!aclcur_reg_box_scoped(c_var, h_ctx)
			|| aclcur_reg_box_allocated(c_var, h_ctx)
			|| (p->m_flag0 & aclcur_flag0_reg(ACLCUR_FLAG0_REG_INLINE_SLICE)));
}

/** deepest value -> var chain this walk follows (a copy of a copy of a chain).
 * bounded like every other chain walk here. */
#define	ACLCUR_VAR_MAX_DEPTH	8

static aclspv_vid_t s_value_var(
		aclspv_vid_t		c_val,
		h_aclspv_ctx_t		h_ctx,
		aclspv_wrd_t		c_depth
		);

/** the walk behind aclcur_reg_var(). */
static aclspv_vid_t s_reg_var_walk(aclspv_vid_t c_reg, h_aclspv_ctx_t h_ctx) {
	aclspv_wrd_t n = h_ctx ? h_ctx->m_num_cursor : 0;
	aclspv_vid_t c = c_reg;
	h_aclcur_t p;

	while(c && n--) {
		ae2f_ifezerr(p = aclcur_get_node(c, h_ctx))
			return 0;
		ae2f_ifnezerr_strict(p->m_class != ACLCUR_REG)
			return 0;

		/** a view is a PART of its root: the var is the root's. */
		if(aclcur_reg_is_view(c, h_ctx)) {
			c = p->m_d.m_reg.m_d.m_ref.m_id;
			continue;
		}

		/** a PARAMETER is an SSA value, and anything else that owns no
		 * storage names no object: neither is something a write can land
		 * in. the view-through-pointer case is answered before the walk —
		 * see s_reg_ptr_value_view. */
		return aclcur_reg_owns_storage(c, h_ctx) ? c : 0;
	}

	return 0;
}

/** is c_reg a VIEW whose chain roots on a POINTER-typed SCOPED variable whose
 * pointee is not Function storage? such a view reads/writes the storage the
 * pointer VALUE names, not the pointer variable, so it shares no var with
 * the root register. */
static aclspv_bool_t s_reg_ptr_value_view(aclspv_vid_t c_reg, h_aclspv_ctx_t h_ctx) {
	aclspv_wrd_t n = h_ctx ? h_ctx->m_num_cursor : 0;
	aclspv_vid_t c = c_reg;
	h_aclcur_t p;

	unless(aclcur_reg_is_view(c_reg, h_ctx))
		return 0;

	while(c && n--) {
		ae2f_ifezerr(p = aclcur_get_node(c, h_ctx))
			return 0;
		ae2f_ifnezerr_strict(p->m_class != ACLCUR_REG)
			return 0;

		unless(aclcur_reg_is_view(c, h_ctx))
			break;

		/** a DEREF step already switched to the POINTEE region: the view's
		 * own box (kind PTR) carries the var cache for it. */
		if(p->m_d.m_reg.m_step == (aclspv_wrd_t)ACLCUR_REGVIEW_STEP_DEREF)
			return 0;

		c = p->m_d.m_reg.m_d.m_ref.m_id;
	}

	ae2f_ifezerr(c)
		return 0;
	ae2f_ifezerr(p = aclcur_get_node(c, h_ctx))
		return 0;

	{
		const aclty_t* ae2f_restrict p_ty = aclty_find(p->m_ty, h_ctx);

		return (aclspv_bool_t)(p_ty && p_ty->m_class == ACLTY_PTR
				&& aclcur_reg_owns_storage(c, h_ctx)
				&& aclcur_reg_box_scoped(c, h_ctx)
				&& p_ty->m_info.m_ptr.m_storage
					!= SpvStorageClassFunction);
	}
}

aclspv_vid_t	aclcur_reg_var(aclspv_vid_t c_reg, h_aclspv_ctx_t h_ctx) {
	aclspv_vid_t c_var;
	h_aclcur_t p = aclcur_get_node(c_reg, h_ctx);

	ae2f_ifezerr(p) return 0;
	ae2f_ifnezerr_strict(p->m_class != ACLCUR_REG) return 0;

	/** a view through a pointer VALUE names the pointee storage, not the
	 * pointer variable: it shares no var (and no box-level var cache) with
	 * the root. answer 0 -> the caller takes the memory path. */
	if(s_reg_ptr_value_view(c_reg, h_ctx))
		return 0;

	/** a view's root, and the var a DEREF view's pointer names, are fixed at
	 * creation: resolve once, not on every store, read and needs_memory call.
	 *
	 * the cache lives on the OBJECT, so every register projecting it shares
	 * one answer — which is the point: the answer is a property of the
	 * storage, and a per-register copy let two views of it disagree. */
	if(aclcur_reg_box_var_resolved(c_reg, h_ctx))
		return aclcur_reg_box_var(c_reg, h_ctx);

	c_var = s_reg_var_walk(c_reg, h_ctx);

	aclcur_reg_box_var_set(c_reg, c_var, h_ctx);

	return c_var;
}

aclspv_bool_t	aclcur_reg_val_current(
		aclspv_vid_t		c_reg,
		const x_aclspv_ctx*	ae2f_restrict	h_ctx
		) {
	const h_aclcur_t p = aclcur_get_node(c_reg, h_ctx);
	const aclspv_vid_t c_var = aclcur_reg_var(c_reg, (h_aclspv_ctx_t)h_ctx);

	ae2f_ifezerr(p)		return 0;
	ae2f_ifezerr(h_ctx)	return 0;

	unless(aclcur_reg_memo_tracked(c_reg, (h_aclspv_ctx_t)h_ctx))
		return 0;

	/** its value is its own ADDRESS (an entry point's interface variable):
	 * no write changes that, so nothing can make it stale. */
	if(aclcur_reg_box_addr_value(c_reg, h_ctx))
		return 1;

	if(c_var) {
		const h_aclcur_t p_var = aclcur_get_node(c_var, h_ctx);

		ae2f_ifezerr(p_var) return 0;

		/** the var was written since this value was taken? */
		{
			h_aclcur_t p_t = aclcur_get_node(
					aclcur_reg_tracker(c_reg, (h_aclspv_ctx_t)h_ctx)
					, h_ctx);

			ae2f_ifezerr(p_t) return 0;

			{
				const aclcur_box_t* ae2f_restrict p_box
					= aclcur_box_at(p_var->m_d.m_reg.m_id_box, h_ctx);
				/* the write generation lives on the box only: every register
				 * has one, so there is no register-side fallback. */
				const aclspv_wrd_t c_gen = p_box ? p_box->m_gen : 0;

				if(p_t->m_d.m_vtrack.m_gen != c_gen)
					return 0;
			}
		}

		/** a write this compiler could not attribute to any var may have
		 * landed here — but only where memory is the authority: a plain SSA
		 * local's value is the flow's, and no pointer can reach it. */
		return (aclspv_bool_t)(
				!aclcur_reg_needs_memory(c_reg, (h_aclspv_ctx_t)h_ctx)
				|| aclcur_reg_memo_alias(c_reg, (h_aclspv_ctx_t)h_ctx)
					== h_ctx->m_gen_alias);
	}

	/** names no var: nothing here can be compared, so the alias watermark the
	 * load path checks decides (see s_load_without_phi). */
	return 1;
}

void	aclcur_reg_val_mark(aclspv_vid_t c_reg, h_aclspv_ctx_t h_ctx) {
	const aclspv_vid_t c_var = aclcur_reg_var(c_reg, h_ctx);
	h_aclcur_t p_t = aclcur_get_node(
			aclcur_reg_tracker(c_reg, h_ctx), h_ctx);
	h_aclcur_t p_var;

	ae2f_ifezerr(p_t) return;

	p_var = c_var ? aclcur_get_node(c_var, h_ctx) : 0;

	/** re-fetch: resolving the var above may have grown the buffer. */
	ae2f_ifezerr(p_t = aclcur_get_node(
				aclcur_reg_tracker(c_reg, h_ctx), h_ctx))
		return;

	{
		const aclcur_box_t* ae2f_restrict p_box = p_var
			? aclcur_box_at(p_var->m_d.m_reg.m_id_box, h_ctx)
			: 0;

		p_t->m_d.m_vtrack.m_gen	= p_box ? p_box->m_gen : 0;
	}
	p_t->m_d.m_vtrack.m_alias	= h_ctx->m_gen_alias;
}

/**
 * record a write that landed in `c_var` (0: a var we cannot name).
 *
 * this is the whole invalidation: every register naming the var sees a
 * generation it did not record, and reloads when it is next read. nothing is
 * walked, nothing is eagerly loaded.
 * */
void	aclcur_reg_gen_wrote(aclspv_vid_t c_var, h_aclspv_ctx_t h_ctx) {
	h_aclcur_t p_var;

	ae2f_ifezerr(h_ctx) return;

	if(c_var) {
		aclcur_box_t* p_box;

		ae2f_ifezerr(p_var = aclcur_get_node(c_var, h_ctx))
			return;

		/** the write lands in the OBJECT, so the object's generation is what
		 * moves — every register viewing it then sees a count it did not
		 * record. the generation lives on the box only. */
		p_box = aclcur_box_at(p_var->m_d.m_reg.m_id_box, h_ctx);

		if(p_box)
			(void)++p_box->m_gen;

		return;
	}

	/** no var: it may be any of them. */
	(void)++h_ctx->m_gen_alias;
}

aclspv_vid_t	aclcur_value_var(aclspv_vid_t c_val, h_aclspv_ctx_t h_ctx) {
	return s_value_var(c_val, h_ctx, 0);
}

aclcur_regid_t	aclcur_reg_of_addr(aclspv_vid_t c_addr, h_aclspv_ctx_t h_ctx) {
	if(!c_addr)
		return 0;

	/** the ADDRESS identifies the OBJECT, so the lookup is over boxes and the
	 * answer is a register projecting the object found. this is what the
	 * per-register field cost: a full scan of every register in the function
	 * on each call, with "the owner wins" decided by a second predicate. */
	return aclcur_box_reg(aclcur_box_of_addr(c_addr, h_ctx), h_ctx);
}

void	aclcur_reg_ptr_var_store(
		aclspv_vid_t	c_reg,
		aclspv_vid_t	c_ptee,
		h_aclspv_ctx_t	h_ctx
		) {
	h_aclcur_t p = aclcur_get_node(c_reg, h_ctx);

	ae2f_ifezerr(p) return;
	ae2f_ifnezerr_strict(p->m_class != ACLCUR_REG) return;

	/** the record belongs to the OBJECT the value was stored into, so every
	 * register projecting it sees the same answer. */
	aclcur_reg_box_ptee_set(c_reg, c_ptee, h_ctx);
}

/** the var a pointer VALUE names, or 0 when it names none we can follow.
 *
 * a value is nameable when it was built from a register's own address: the
 * address-of carve emits `OpCopyObject <register>`, an entry-point argument
 * load copies the variable's own address, a view's address is an
 * OpAccessChain over the root. anything else — a pointer parameter, a pointer
 * read back from a pointer variable, a cast — names nothing, and the caller
 * must be conservative.
 * */
static aclspv_vid_t s_value_var(
		aclspv_vid_t		c_val,
		h_aclspv_ctx_t		h_ctx,
		aclspv_wrd_t		c_depth
		) {
	h_aclcur_t p;

	if(!c_val || c_depth >= ACLCUR_VAR_MAX_DEPTH)
		return 0;

	/** a value may be a register's ADDRESS, which is a SPIR-V id that can
	 * collide with another node's identity: resolve it as an address first. */
	{
		const aclcur_regid_t c_reg = aclcur_reg_of_addr(c_val, h_ctx);

		if(c_reg)
			return aclcur_reg_var(c_reg, h_ctx);
	}

	ae2f_ifezerr(p = aclcur_get_node(c_val, h_ctx))
		return 0;

	switch(p->m_class) {
		/** the value IS a register: its id is the pointer to it. */
		case ACLCUR_REG:
			return aclcur_reg_var(c_val, h_ctx);

		/** loading a register whose read yields its own address (the entry
		 * point's interface variable) is that address. a plain memory load
		 * reads a pointer value somebody else wrote: not nameable here. */
		case ACLCUR_LOAD:
			{
				h_aclcur_t p_reg = aclcur_get_node(
						p->m_d.m_load.m_reg, h_ctx);

				if(!p_reg)
					return 0;

				if(aclcur_reg_box_addr_value(p->m_d.m_load.m_reg, h_ctx))
					return aclcur_reg_var(
							p->m_d.m_load.m_reg, h_ctx);

				/** a pointer the program stored: the store recorded what it
				 * pointed at. */
				if(aclcur_reg_box_ptee_recorded(p->m_d.m_load.m_reg, h_ctx))
					return aclcur_reg_box_ptee(p->m_d.m_load.m_reg, h_ctx);

				return 0;
			}

		/** `&x` wraps the address in OpCopyObject, exactly because a store
		 * needs a typed pointer VALUE (see aclexpr_carve1_address); unwrap it
		 * to the address itself. */
		case ACLCUR_OP1:
			return (p->m_d.m_op.m_op == SpvOpCopyObject)
				? s_value_var(p->m_d.m_op.m_o[0], h_ctx, c_depth + 1)
				: 0;

		/** OpAccessChain: the view's address is its BASE's address plus
		 * indices, so the var is the base's — a part of it, not a different
		 * one. */
		case ACLCUR_OP2:
			return (p->m_d.m_op.m_op == SpvOpAccessChain)
				? s_value_var(p->m_d.m_op.m_o[0], h_ctx, c_depth + 1)
				: 0;

		default:
			return 0;
	}
}

aclspv_bool_t	aclcur_reg_is_view(
		aclcur_regid_t			c_reg,
		const x_aclspv_ctx* ae2f_restrict	h_ctx) {
	const h_aclcur_t p = aclcur_get_node(c_reg, h_ctx);

	if(!p || p->m_class != ACLCUR_REG)
		return 0;

	return (aclspv_bool_t)(p->m_d.m_reg.m_d.m_ref.m_id != 0);
}

aclcur_regid_t	aclcur_reg_alias2(
		aclcur_regid_t c_reg,
		aclcur_regid_t c_parent,
		h_aclspv_ctx_t h_ctx
		) {
	h_aclcur_t p_reg;
	h_aclcur_t p_parent;

	ae2f_ifezerr(p_reg = aclcur_get_node(c_reg, h_ctx))
		return 0;
	ae2f_ifezerr(p_parent = aclcur_get_node(c_parent, h_ctx))
		return 0;

	ae2f_ifnezerr_strict(p_reg->m_class != ACLCUR_REG)
		return 0;
	ae2f_ifnezerr_strict(p_parent->m_class != ACLCUR_REG)
		return 0;

	/** a self-link would loop the child list forever. */
	ae2f_ifnezerr_strict(c_reg == c_parent)
		return 0;

	p_reg->m_d.m_reg.m_d.m_ref.m_id	= c_parent;
	p_reg->m_d.m_reg.m_id_child_nxt	= p_parent->m_d.m_reg.m_id_child_head;
	p_parent->m_d.m_reg.m_id_child_head	= c_reg;

	/** a DEREF view names the storage the parent's POINTER VALUE points at,
	 * which is not the parent's own object: it gets its own box (kind PTR)
	 * whose `m_id_var` names what the pointer points at when that is a var
	 * the function can name. any other view projects its parent's box. */
	if(p_reg->m_d.m_reg.m_step == (aclspv_wrd_t)ACLCUR_REGVIEW_STEP_DEREF) {
		const aclcur_idx_t c_box = aclcur_box_mint(
				(aclspv_wrd_t)ACLCUR_BOX_KIND_PTR
				, p_reg->m_d.m_reg.m_storage_class, 0, h_ctx);
		aclcur_vtrackid_t c_track = 0;
		const aclcur_box_t* p_box;
		aclspv_vid_t c_ptr = 0;

		ae2f_ifnezerr_strict(c_box == ACLCUR_IDX_INVAL)
			return 0;

		ae2f_ifezerr(p_reg = aclcur_get_node(c_reg, h_ctx))
			return 0;

		p_reg->m_d.m_reg.m_id_box = c_box;

		ae2f_ifezerr(p_box = aclcur_box_at(c_box, h_ctx))
			return 0;

		c_track = p_box->m_id_tracker;

		/** the var the pointer value names, cached on the box. the pointer
		 * value of the parent may allocate (a load), so re-fetch the nodes
		 * after reading it. */
		{
			aclcur_regid_t c_holder = c_parent;
			aclspv_vid_t c_val = aclcur_reg_ptrval(c_holder, h_ctx);

			if(c_val)
				c_ptr = aclcur_value_var(c_val, h_ctx);
		}

		ae2f_ifezerr(p_reg = aclcur_get_node(c_reg, h_ctx))
			return 0;

		p_reg->m_d.m_reg.m_id_tracker = c_track;

		aclcur_reg_box_var_set(c_reg, c_ptr, h_ctx);

		return c_reg;
	}

	/** THE VIEW PROJECTS ITS PARENT'S OBJECT: the parent link and the box
	 * index say so. the parent link is kept for the child list (the chain
	 * walk and the invalidation sweep read it), and the box index is what
	 * every "is this the same storage" question now reads. */
	p_reg->m_d.m_reg.m_id_box	= p_parent->m_d.m_reg.m_id_box;

	/** the view views the sub-tracker of its parent's tracker, describing the
	 * hop it adds. minted here, at creation, so the lookup stays a field
	 * read. the mint allocates, so both registers are re-fetched. */
	{
		const aclspv_wrd_t c_step = p_reg->m_d.m_reg.m_step;
		const aclspv_id_t c_idx = p_reg->m_d.m_reg.m_id_idx;
		const aclcur_vtrackid_t c_pa = p_parent->m_d.m_reg.m_id_tracker;
		aclcur_vtrackid_t c_track = 0;

		if(c_pa)
			c_track = aclcur_vtrack_mint(c_pa, c_step, c_idx, h_ctx);

		ae2f_ifezerr(p_reg = aclcur_get_node(c_reg, h_ctx))
			return 0;

		p_reg->m_d.m_reg.m_id_tracker = c_track;
	}

	/** NO eager ACLCUR_FLAG0_REG_ALLOCATED propagation: the parent is
	 * materialized only when liveness asks for it (aclcur_regvar_emit_reg
	 * follows ALIAS2 descendants) or when its address is taken
	 * (aclexpr_ptr_taken). an SSA-only view leaves no storage behind. */

	return c_reg;
}

void	aclcur_reg_untrack(aclspv_vid_t c_reg, h_aclspv_ctx_t h_ctx) {
	h_aclcur_t p;
	aclspv_vid_t c_self;

	c_self = aclcur_reg_resolve(c_reg, h_ctx);
	ae2f_ifezerr(c_self)	return;

	/** a function parameter is an SSA value, not branch state: no label
	 * sweep may clear it. */
	ae2f_ifezerr(p = aclcur_get_node(c_self, h_ctx))
		return;

	if(aclcur_reg_box_kind(c_reg, h_ctx) == (aclspv_wrd_t)ACLCUR_BOX_KIND_PARAM)
		return;

	/** the whole invalidation is ONE subtree clear over the TRACKER tree.
	 *
	 * it used to be two walks over the REGISTER graph — every ALIAS2
	 * ancestor, then every ALIAS2 descendant recursively — because each
	 * register carried its own copy of the memo and the copies had to be
	 * kept coherent by hand. now there is one memo per storage object, and
	 * the sub-views of it are the tracker's own children, so the relation
	 * the old walk had to reconstruct is the tree's structure. */
	aclcur_reg_memo_clear(c_self, h_ctx);
}

aclcur_regid_t aclcur_cfg_reg1(
		aclcur_regid_t		c_varid_opt,
		CXCursor		c_cur,
		aclty_id_t		c_ty,
		aclspv_wrd_t		c_storage_class,
		const aclcur_reg_t*	c_in_opt,
		h_aclspv_ctx_t		h_ctx
		) {
	aclspv_id_t id;
	aclcur_idx_t idx_box = ACLCUR_IDX_INVAL;
	h_aclcur_t p;

	ae2f_ifezerr(id = aclcur_cfg_node(c_varid_opt, h_ctx))
		return 0;

	ae2f_ifezerr(p = aclcur_get_node(id, h_ctx))
		return 0;

	p->m_class			= ACLCUR_REG;
	p->m_cur			= c_cur;
	p->m_ty				= c_ty;
	p->m_d.m_reg.m_storage_class	= c_storage_class;

	if(c_in_opt)
		p->m_d.m_reg.m_in = c_in_opt->m_in;

	/** m_step only becomes meaningful once the register is a view. */
	p->m_d.m_reg.m_step	= 0;

	/** SCOPED initialisation (the only varied part of the store policy):
	 * a Function-storage register's value lives in SSA and needs no
	 * memory; every other storage class is observable outside the SSA
	 * scope, so its stores must reach memory. the store path reads the
	 * flag uniformly (see aclcur_store_reg). */
	/** created inside an inlined body's loop scaffold: local to it. */
	if(aclemit_inline_nested(h_ctx))
		p->m_flag0 |= aclcur_flag0_reg(ACLCUR_FLAG0_REG_INLINE_SLICE);

	/** THE STORAGE OBJECT. this creator is the one that OWNS storage, so it is
	 * the one that mints the box; a view (aclcur_reg_view) projects an existing
	 * one instead. the box carries what belongs to the OBJECT rather than to
	 * any one register that views it: the storage class, the root value
	 * tracker, and the write generation. */
	idx_box = aclcur_box_mint(
			(aclspv_wrd_t)ACLCUR_BOX_KIND_VAR
			, c_storage_class
			, (aclspv_bool_t)(c_storage_class == (aclspv_wrd_t)SpvStorageClassFunction)
			, h_ctx);

	ae2f_ifnezerr_strict(idx_box == ACLCUR_IDX_INVAL)
		return 0;

	/** the box mint allocated: re-fetch before writing to the register. */
	ae2f_ifezerr(p = aclcur_get_node(id, h_ctx))
		return 0;

	p->m_d.m_reg.m_id_box = idx_box;

	/** a register that owns storage emits its own OpVariable, so its identity
	 * doubles as the OBJECT's address. the entry-point argument and
	 * function-parameter paths replace this with the id they emitted. */
	if(c_in_opt)
		aclcur_reg_box_addr_set(id, id, h_ctx);

	/** the register caches its object's ROOT tracker, so aclcur_reg_tracker
	 * stays the O(1) field read the whole layer depends on. the memo itself
	 * lives on that tracker; a view caches the SUB-tracker its own chain
	 * names. */
	{
		const aclcur_box_t* p_box = aclcur_box_at(idx_box, h_ctx);

		ae2f_ifezerr(p_box)
			return 0;

		p->m_d.m_reg.m_id_tracker = p_box->m_id_tracker;
	}

	return id;
}
