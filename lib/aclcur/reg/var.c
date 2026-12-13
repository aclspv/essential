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

#include "./var.h"
#include "../common.h"
#include "../util.h"
#include "../ssa.h"
#include "../lbl/reach.h"

#include <aclty.h>
#include <aclspv.h>
#include <aclutil/emitx.h>
#include <ae2f/Cxx/Constexpr.h>

aclspv_id_t	aclcur_regvar_addr(aclspv_id_t c_reg, h_aclspv_ctx_t h_ctx) {
	h_aclcur_t p;

	/** an OpVariable / OpFunctionParameter result id is already the pointer to
	 * the storage it declares: taking the register's address is that id
	 * passthrough, no opcode. it is the ADDRESS field, not the node's identity
	 * — see aclcur_reg_t::m_id_addr. */
	ae2f_ifezerr(p = aclcur_get_node(c_reg, h_ctx))
		return 0;

	return p->m_d.m_reg.m_id_addr;
}

aclconst_specsz	aclcur_regvar_size(aclspv_id_t c_reg, h_aclspv_ctx_t h_ctx) {
	ae2f_constexpr aclconst_specsz ZER = {0, };
	h_aclcur_t p;

	ae2f_ifezerr(p = aclcur_get_node(c_reg, h_ctx))
		return ZER;

	/** guard, mirroring resolve()/addr(): only a register node owns a
	 * type here. */
	ae2f_ifnezerr_strict(p->m_class != ACLCUR_REG)
		return ZER;

	/** the register's storage is exactly one object of its own type. */
	return aclty_getsize(p->m_ty, h_ctx);
}

/** is c_reg c_root itself, or an ALIAS2 view descended from c_root?
 *
 * a LOAD / STORE node records the register it was issued on, and for a
 * view that is the VIEW, not the root that owns the storage. the keep
 * scan below has to see through the ALIAS2 chain so a root whose only
 * access is through a view still earns its OpVariable. bounded by the
 * cursor count, exactly as aclcur_reg_resolve(). */
static aclspv_bool_t	s_reg_is_view_of(
		aclspv_id_t	c_root,
		aclspv_id_t	c_reg,
		h_aclspv_ctx_t	h_ctx
		) {
	aclspv_wrd_t n = h_ctx ? h_ctx->m_num_cursor : 0;
	aclspv_id_t c = c_reg;

	while(c && n--) {
		h_aclcur_t p;

		ae2f_ifezerr(p = aclcur_get_node(c, h_ctx))
			return 0;
		ae2f_ifnezerr_strict(p->m_class != ACLCUR_REG)
			return 0;

		if(c == c_root)
			return 1;

		if(!(p->m_flag0 & aclcur_flag0_reg(ACLCUR_FLAG0_REG_ALIAS2)))
			return 0;

		c = p->m_d.m_reg.m_d.m_ref.m_id;
	}

	return 0;
}

aclspv_compile_t	aclcur_regvar_emit_reg(aclcur_regid_root_t c_reg, h_aclspv_ctx_t h_ctx) {
	h_aclcur_t p;
	aclspv_id_t ty;

	ae2f_ifezerr(p = aclcur_get_node(c_reg, h_ctx))
		return ACLSPV_COMPILE_UNHANDLED;

	ae2f_ifezerr(ty = aclty_mk_ptr(
				p->m_ty
				, (enum SpvStorageClass_)p->m_d.m_reg.m_storage_class
				, h_ctx))
		return ACLSPV_COMPILE_ALLOC_FAILED;

	if(p->m_d.m_reg.m_storage_class == SpvStorageClassFunction) {
		aclspv_wrd_t j;
		aclspv_bool_t keep;
		aclspv_bool_t c_ptr_value;

		/** a function variable earns its OpVariable only when an emitted
		 * instruction references its storage: a seed or explicit load, an
		 * explicit (call-boundary) store, an access through an ALIAS2
		 * view of it (a LOAD / STORE records the view, see
		 * s_reg_is_view_of), or the register being marked
		 * ACLCUR_FLAG0_REG_ALLOCATED — its address is taken, so the
		 * storage must exist even with no live access. value-flow
		 * registers carry their values in SSA and never touch memory, so
		 * their variables would be dead weight — and a reference whose
		 * block is powered off at emission would dangle. */
		keep = (aclspv_bool_t)(p->m_flag0 & aclcur_flag0_reg(ACLCUR_FLAG0_REG_ALLOCATED));
		c_ptr_value = 0;

		/** a SCOPED POINTER register is a VALUE: a chain over it roots on the
		 * pointer it carries (s_regview_base), so a load through that chain
		 * references no storage of its own — and spir-v's Logical addressing
		 * lets no OpVariable hold a `ptr<Function, T>` anyway. */
		{
			const aclty_t* ae2f_restrict p_ty_var
				= aclty_find(p->m_ty, h_ctx);

			c_ptr_value = (aclspv_bool_t)(p_ty_var
					&& p_ty_var->m_class == ACLTY_PTR
					&& (p->m_flag0
						& aclcur_flag0_reg(ACLCUR_FLAG0_REG_SCOPED)));
		}

		unless(keep || c_ptr_value)
		for(j = 0; j < h_ctx->m_num_cursor; ++j) {
			h_aclcur_t q = &s_get_buf(h_ctx)[j];

			if(q->m_class == ACLCUR_LOAD
			&& s_reg_is_view_of(c_reg, q->m_d.m_load.m_reg, h_ctx)
			&& aclcur_ssa_lbl_live(q->m_lbl, h_ctx)) {
				keep = 1;
				break;
			}
			if(q->m_class == ACLCUR_STORE
			&& s_reg_is_view_of(c_reg, q->m_d.m_store.m_reg, h_ctx)
			&& aclcur_ssa_lbl_live(q->m_lbl, h_ctx)
			&& (q->m_flag0 & aclcur_flag0_store(ACLCUR_FLAG0_STORE_EXPLICIT))) {
				keep = 1;
				break;
			}
		}
		unless(keep)
			return ACLSPV_COMPILE_OK;

		ae2f_ifezerr(h_ctx->m_count.m_fndef = aclutil_emitx_4(
					&h_ctx->m_section.m_fndef
					, h_ctx->m_count.m_fndef
					, SpvOpVariable
					, ty
					, p->m_d.m_reg.m_id_addr
					, p->m_d.m_reg.m_storage_class
					)) return ACLSPV_COMPILE_ALLOC_FAILED;
	} else {
		ae2f_ifezerr(h_ctx->m_count.m_vars = aclutil_emitx_4(
					&h_ctx->m_section.m_vars
					, h_ctx->m_count.m_vars
					, SpvOpVariable
					, ty
					, p->m_d.m_reg.m_id_addr
					, p->m_d.m_reg.m_storage_class
					)) return ACLSPV_COMPILE_ALLOC_FAILED;
	}

	return ACLSPV_COMPILE_OK;
}

/** a merge with more predecessors than this falls back to a plain OpLoad. */
#define	ACLCUR_EMIT_PHI_MAX_PRED		64

/** register a predecessor label of the load's block, deduplicated.
 * 0 return: the predecessor buffer overflowed. */
static aclspv_bool_t	s_phi_pred_add(
		aclspv_id_t		c_pred,
		aclspv_id_t* ae2f_restrict	buf,
		aclspv_wrd_t		c_max,
		aclspv_wrd_t* ae2f_restrict	rdwr_n
		) {
	aclspv_wrd_t i;

	for(i = *rdwr_n; i --> 0; )
		if(buf[i] == c_pred)
			return 1;

	if(*rdwr_n >= c_max)
		return 0;

	buf[(*rdwr_n)++] = c_pred;
	return 1;
}

/** label id of the block the cursor at idx sits in.
 * the root label occupies cursor 0, so the backward scan terminates. */
static aclspv_id_t	s_phi_block_lbl(aclspv_wrd_t idx, h_aclspv_ctx_t h_ctx) {
	aclspv_wrd_t j = idx;

	while(j) {
		h_aclcur_t q = &s_get_buf(h_ctx)[--j];
		if(q->m_class == ACLCUR_LBL)
			return q->m_id;
	}

	return 0;
}

/** decide whether p_load may be emitted as OpPhi instead of OpLoad.
 *
 * WHEN THIS RUNS. only for a load whose register still goes to memory. a
 * Function-storage local does not: aclcur_store_reg records the stored value
 * in SSA (aclcur_reg_memo_track) and the merge reads it back as a value, so no
 * OpLoad of such a register is ever carved and no phi is ever attached to one.
 * the registers that DO keep a memory load — and so can carry a phi chain —
 * are the ones aclcur_reg_needs_memory reports true for, reached through
 * aclcur_regvar_emit_loadof with c_volatile clear.
 *
 * passes iff: the load's block has at least one immediate predecessor, every
 * immediate predecessor carries a phi entry (entries whose label is not a
 * predecessor are DFS artifacts and are dropped), each entry's STORE resolves
 * to a real value — a phi operand is a value, and for this path the value is
 * what memory holds — and nothing that emits into the function body precedes
 * the load inside its block (OpPhi must be the first instruction).
 *
 * a loop's load is refused outright: the phi's back-edge operand would be
 * defined in a block that does not dominate the merge.
 *
 * on success, rdwr_keeps[] holds (value, label) pairs and *rdwr_n the count.
 * */
static aclspv_bool_t	s_phi_emit_ready(
		h_aclcur_t			p_load,
		h_aclspv_ctx_t			h_ctx,
		aclspv_id_t* ae2f_restrict	rdwr_keeps,
		aclspv_wrd_t* ae2f_restrict	rdwr_n
		) {
	aclspv_wrd_t i;
	aclspv_wrd_t npd;
	aclspv_id_t pds[ACLCUR_EMIT_PHI_MAX_PRED];
	aclspv_id_t c_lbl;
	aclspv_id_t id_phi;
	h_aclcur_t p_lbl;

	c_lbl	= p_load->m_lbl;
	npd	= 0;

	/** a loop block's memory load stays a plain OpLoad: the phi's
	 * back-edge operand would be defined in a block that does not
	 * dominate the merge. this is what keeps the transform from firing on a
	 * phi chain that spans a loop, and it is the one place a loop question is
	 * asked on this path. */
	if(aclcur_lbl_in_cycle(c_lbl, h_ctx))
		return 0;

	/** immediate predecessors of the load's block: every branch whose
	 * target is the block contributes the block it sits in. */
	for(i = 0; i < h_ctx->m_num_cursor; ++i) {
		h_aclcur_t q = &s_get_buf(h_ctx)[i];

		switch(q->m_class) {
			case ACLCUR_J:
				if(q->m_d.m_j.m_lbl != c_lbl)
					break;
				if(!s_phi_pred_add(s_phi_block_lbl(i, h_ctx), pds, ACLCUR_EMIT_PHI_MAX_PRED, &npd))
					return 0;
				break;

			case ACLCUR_JC:
				if(q->m_d.m_jc.m_lbl_true == c_lbl
				|| q->m_d.m_jc.m_lbl_false == c_lbl
				|| q->m_d.m_jc.m_merge == c_lbl) {
					if(!s_phi_pred_add(s_phi_block_lbl(i, h_ctx), pds, ACLCUR_EMIT_PHI_MAX_PRED, &npd))
						return 0;
				}
				break;

			case ACLCUR_SW: {
				aclspv_id_t p_blk = s_phi_block_lbl(i, h_ctx);
				aclspv_wrd_t idx;

				/** selection merge is metadata, not a branch edge. */
				if(q->m_d.m_sw.m_default == c_lbl) {
					if(!s_phi_pred_add(p_blk, pds, ACLCUR_EMIT_PHI_MAX_PRED, &npd))
						return 0;
				}

				idx = q->m_d.m_sw.m_cases_head;
				while(idx) {
					h_aclcur_t p_case = aclcur_get_node_idx(idx, h_ctx);

					if(!p_case || p_case->m_class != ACLCUR_SW_CASE)
						break;

					if(p_case->m_d.m_sw_case.m_lbl == c_lbl) {
						if(!s_phi_pred_add(p_blk, pds, ACLCUR_EMIT_PHI_MAX_PRED, &npd))
							return 0;
						break;
					}

					idx = p_case->m_d.m_sw_case.m_nxt;
				}
				break;
			}

			default:
				break;
		}
	}

	/** no predecessor at all: a phi needs at least one (value, label) pair. */
	if(!npd)
		return 0;

	/** exactness: every predecessor must carry a phi entry. */
	*rdwr_n	= 0;
	id_phi	= p_load->m_d.m_load.m_phi;
	while(id_phi) {
		h_aclcur_t q_phi	= aclcur_get_node(id_phi, h_ctx);
		aclspv_wrd_t j;

		if(!q_phi)
			return 0;

		for(j = npd; j --> 0; ) {
			if(q_phi->m_d.m_phi.m_lbl == pds[j]) {
				h_aclcur_t p_store = aclcur_get_node(q_phi->m_val, h_ctx);

				/** the phi's value: the STORE node's stored value. */
				if(!p_store || !p_store->m_val)
					return 0;

				rdwr_keeps[(*rdwr_n) * 2]	= p_store->m_val;
				rdwr_keeps[(*rdwr_n) * 2 + 1]	= q_phi->m_d.m_phi.m_lbl;
				++*rdwr_n;
				break;
			}
		}

		id_phi	= q_phi->m_d.m_phi.m_nxt;
	}

	if(*rdwr_n != npd)
		return 0;

	/** OpPhi must be the first instruction of its block: anything emitting
	 * into the function body before the load forces a plain OpLoad. */
	p_lbl	= aclcur_get_node(c_lbl, h_ctx);
	if(!p_lbl || p_lbl->m_class != ACLCUR_LBL)
		return 0;

	{
		const aclspv_wrd_t idx		= (aclspv_wrd_t)(p_load - s_get_buf(h_ctx));
		const aclspv_wrd_t lbl_idx	= (aclspv_wrd_t)(p_lbl - s_get_buf(h_ctx));

		for(i = lbl_idx + 1; i < idx; ++i) {
			h_aclcur_t q = &s_get_buf(h_ctx)[i];
			switch(q->m_class) {
				case ACLCUR_J:
				case ACLCUR_JC:
				case ACLCUR_RET:
				case ACLCUR_LOAD:
				case ACLCUR_STORE:
				case ACLCUR_OP1:
				case ACLCUR_OP2:
				case ACLCUR_OP3:
				case ACLCUR_OPX:
					return 0;
				default:
					break;
			}
		}
	}

	return 1;
}

/** identity pointer producer: a stock variable register's memory operand
 * is its own id — an OpVariable / OpFunctionParameter result id is
 * already the pointer to its storage. */
static aclspv_compile_t	s_id_ptr(
		aclspv_id_t c_reg
		, aclspv_id_t* ae2f_restrict wr_ptr
		, ae2f_unused h_aclspv_ctx_t h_ctx
		) {
	*wr_ptr	= c_reg;
	return ACLSPV_COMPILE_OK;
}

/** storage class of the pointer a load/store memory operand names. an
 * OpAccessChain / parameter / register node carries its pointer type in
 * m_ty. */
static enum SpvStorageClass_ s_ptr_storage(
		const aclspv_id_t	c_ptr,
		const h_aclspv_ctx_t	h_ctx
		) {
	h_aclcur_t p = aclcur_get_node(c_ptr, h_ctx);
	const aclty_t* ae2f_restrict p_ty;

	if(!p || !p->m_ty)
		return SpvStorageClassMax;

	p_ty = aclty_find(p->m_ty, h_ctx);

	if(!p_ty || p_ty->m_class != ACLTY_PTR)
		return SpvStorageClassMax;

	return (enum SpvStorageClass_)p_ty->m_info.m_ptr.m_storage;
}

aclspv_compile_t	aclcur_regvar_emit_loadof(
		aclspv_id_t c_id
		, h_aclspv_ctx_t h_ctx
		, aclcur_regvar_ptr_t* fn_ptr
		, aclspv_bool_t c_volatile
		) {
	h_aclcur_t p;
	h_aclcur_t p_reg;
	aclspv_compile_t err;
	aclspv_id_t id_ptr;
	aclspv_wrd_t nkeep;
	aclspv_wrd_t i;
	aclspv_id_t keeps[ACLCUR_EMIT_PHI_MAX_PRED * 2];
	aclspv_bool_t c_psb;
	aclspv_wrd_t algn;

	ae2f_ifezerr(p = aclcur_get_node(c_id, h_ctx))
		return ACLSPV_COMPILE_UNHANDLED;
	ae2f_ifezerr(p_reg = aclcur_get_node(p->m_d.m_load.m_reg, h_ctx))
		return ACLSPV_COMPILE_UNHANDLED;

	/** short-circuit merge: a complete phi chain on the load means the value
	 * converges here; emit OpPhi in place of the OpLoad. the phi
	 * materialization is pointer-independent — only the OpLoad path
	 * consults the producer — and the explicit (volatile) form takes the
	 * load path directly. */
	if(!c_volatile
	&& p->m_d.m_load.m_num_phi
	&& s_phi_emit_ready(p, h_ctx, keeps, &nkeep)) {
		const aclspv_wrd_t	ANCHOUR = h_ctx->m_count.m_fnimpl;
		aclspv_wrd_t* ae2f_restrict wr;

		/** OpPhi layout: [opcode|3+2n] [ty] [result] (value label)*n */
		ae2f_ifezerr(h_ctx->m_count.m_fnimpl = aclutil_emit_wrd(
					&h_ctx->m_section.m_fnimpl
					, h_ctx->m_count.m_fnimpl + 2 + 2 * nkeep
					, 0
					)) return ACLSPV_COMPILE_ALLOC_FAILED;

		wr	= &aclutil_get_wrd_of_vec(&h_ctx->m_section.m_fnimpl)[ANCHOUR];
		wr[0]	= aclspv_opcode_to_wrd(SpvOpPhi, 2 + 2 * nkeep);
		wr[1]	= aclty_type_id(p_reg->m_ty, h_ctx);
		wr[2]	= c_id;

		for(i = nkeep; i --> 0; ) {
			wr[3 + 2 * i]		= keeps[2 * i];
			wr[3 + 2 * i + 1]	= keeps[2 * i + 1];
		}

		return ACLSPV_COMPILE_OK;
	}

	/** the OpLoad memory operand: the register id by default, or the
	 * producer's pointer — e.g. an ALIAS2 view chain minted as a
	 * freshly emitted OpAccessChain. */
	id_ptr = p->m_d.m_load.m_addr;

	if(!id_ptr) {
		ae2f_ifnezerr(err = fn_ptr(p->m_d.m_load.m_reg, &id_ptr, h_ctx))
			return err;
	}

	c_psb = (aclspv_bool_t)(s_ptr_storage(id_ptr, h_ctx)
			== SpvStorageClassPhysicalStorageBuffer);
	algn = aclty_getalign(p_reg->m_ty, h_ctx);
	unless(algn) algn = 1;

	if(c_psb) {
		/** PhysicalStorageBuffer loads must name Aligned. */
		ae2f_ifezerr(h_ctx->m_count.m_fnimpl = aclutil_emitx_6(
					&h_ctx->m_section.m_fnimpl
					, h_ctx->m_count.m_fnimpl
					, SpvOpLoad
					, aclty_type_id(p_reg->m_ty, h_ctx)
					, c_id
					, id_ptr
					, (c_volatile ? (aclspv_wrd_t)SpvMemoryAccessVolatileMask : 0)
						| (aclspv_wrd_t)SpvMemoryAccessAlignedMask
					, algn
					)) return ACLSPV_COMPILE_ALLOC_FAILED;
	} else if(c_volatile) {
		/** volatile load: OpLoad with the Volatile memory-access operand. */
		ae2f_ifezerr(h_ctx->m_count.m_fnimpl = aclutil_emitx_5(
					&h_ctx->m_section.m_fnimpl
					, h_ctx->m_count.m_fnimpl
					, SpvOpLoad
					, aclty_type_id(p_reg->m_ty, h_ctx)
					, c_id
					, id_ptr
					, SpvMemoryAccessVolatileMask
					)) return ACLSPV_COMPILE_ALLOC_FAILED;
	} else {
		ae2f_ifezerr(h_ctx->m_count.m_fnimpl = aclutil_emitx_4(
					&h_ctx->m_section.m_fnimpl
					, h_ctx->m_count.m_fnimpl
					, SpvOpLoad
					, aclty_type_id(p_reg->m_ty, h_ctx)
					, c_id
					, id_ptr
					)) return ACLSPV_COMPILE_ALLOC_FAILED;
	}

	return ACLSPV_COMPILE_OK;
}

aclspv_compile_t	aclcur_regvar_emit_load(aclspv_id_t c_id, h_aclspv_ctx_t h_ctx) {
	/** stock load: the register id is its own memory operand. */
	return aclcur_regvar_emit_loadof(c_id, h_ctx, s_id_ptr, 0);
}

aclspv_compile_t	aclcur_regvar_emit_load_explicit(aclspv_id_t c_id, h_aclspv_ctx_t h_ctx) {
	/** stock explicit (volatile) load: the register id is its own memory
	 * operand. */
	return aclcur_regvar_emit_loadof(c_id, h_ctx, s_id_ptr, 1);
}

aclspv_compile_t	aclcur_regvar_emit_storeof(
		aclspv_id_t c_id
		, h_aclspv_ctx_t h_ctx
		, aclcur_regvar_ptr_t* fn_ptr
		, aclspv_bool_t c_volatile
		) {
	h_aclcur_t p;
	h_aclcur_t p_reg;
	aclspv_compile_t err;
	aclspv_id_t id_ptr;
	aclspv_bool_t c_psb;
	aclspv_wrd_t algn;

	ae2f_ifezerr(p = aclcur_get_node(c_id, h_ctx))
		return ACLSPV_COMPILE_UNHANDLED;

	ae2f_ifezerr(p_reg = aclcur_get_node(p->m_d.m_store.m_reg, h_ctx))
		return ACLSPV_COMPILE_UNHANDLED;

	/** a non-explicit store is a pure SSA definition of the register's
	 * value UNLESS the stored register's storage must exist in memory
	 * (non-SCOPED root, or an address-taken root) — then the value is
	 * observable outside the SSA scope and must be written. the mode is
	 * re-resolved from the storage root HERE, at emit time: all carving
	 * (including any address-of that demotes the root) precedes the emit
	 * pass, so a store carved before the root's address was taken still
	 * emits its OpStore. */
	unless(c_volatile
	|| (p->m_flag0 & aclcur_flag0_store(ACLCUR_FLAG0_STORE_EXPLICIT))
	|| aclcur_reg_needs_memory(p->m_d.m_store.m_reg, h_ctx))
		return ACLSPV_COMPILE_OK;

	/** the OpStore memory operand: the register id by default, or the
	 * producer's pointer. */
	id_ptr = p->m_d.m_store.m_addr;

	if(!id_ptr) {
		ae2f_ifnezerr(err = fn_ptr(p->m_d.m_store.m_reg, &id_ptr, h_ctx))
			return err;
	}

	c_psb = (aclspv_bool_t)(s_ptr_storage(id_ptr, h_ctx)
			== SpvStorageClassPhysicalStorageBuffer);
	algn = aclty_getalign(p_reg->m_ty, h_ctx);
	unless(algn) algn = 1;

	if(c_psb) {
		/** PhysicalStorageBuffer stores must name Aligned. */
		ae2f_ifezerr(h_ctx->m_count.m_fnimpl = aclutil_emitx_5(
					&h_ctx->m_section.m_fnimpl
					, h_ctx->m_count.m_fnimpl
					, SpvOpStore
					, id_ptr
					, p->m_val
					, (c_volatile ? (aclspv_wrd_t)SpvMemoryAccessVolatileMask : 0)
						| (aclspv_wrd_t)SpvMemoryAccessAlignedMask
					, algn
					)) return ACLSPV_COMPILE_ALLOC_FAILED;
	} else {
		ae2f_ifezerr(h_ctx->m_count.m_fnimpl = aclutil_emitx_3(
					&h_ctx->m_section.m_fnimpl
					, h_ctx->m_count.m_fnimpl
					, SpvOpStore
					, id_ptr
					, p->m_val
					)) return ACLSPV_COMPILE_ALLOC_FAILED;
	}

	return ACLSPV_COMPILE_OK;
}

aclspv_compile_t	aclcur_regvar_emit_store(aclspv_id_t c_id, h_aclspv_ctx_t h_ctx) {
	/** stock store: the register id is its own memory operand; the
	 * ACLCUR_FLAG0_STORE_EXPLICIT gating lives in the of-variant. */
	return aclcur_regvar_emit_storeof(c_id, h_ctx, s_id_ptr, 0);
}

aclspv_compile_t	aclcur_regvar_emit_store_explicit(aclspv_id_t c_id, h_aclspv_ctx_t h_ctx) {
	/** stock explicit store: the register id is its own memory operand. */
	return aclcur_regvar_emit_storeof(c_id, h_ctx, s_id_ptr, 1);
}
