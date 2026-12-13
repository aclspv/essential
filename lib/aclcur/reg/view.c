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

#include "./view.h"
#include "./var.h"
#include "../common.h"
#include "../op.h"
#include "../util.h"
#include "../load/get.h"
#include "../reg.h"
#include "../vtrack.h"

#include <util/log.h>
#include <aclty.h>
#include <aclspv.h>
#include <aclutil/emitx.h>
#include <aclctx/id.h>
#include <aclcfg/ptr.h>
#include <acldiag/loc.h>
#include <ae2f/Cxx/Constexpr.h>

/** OpAccessChain index-chain depth cap (fixed-size accumulator). */
#define	ACLCUR_REGVIEW_CHAIN_MAX		__ACLSPV_OPACC_IDX_MAX

/** the address of an ALIAS2 view: one OpAccessChain per chain level,
 * root-most first, each a real node.
 *
 * node-based, not words appended into m_fnimpl: the index of a dynamic
 * subscript (`a[idx]`) is itself an instruction emitted during the emit pass,
 * so a chain appended during evaluation would reference an id that does not
 * exist yet. Configuring the chain as a node lets the emit pass order it
 * after whatever its operands came from.
 *
 * applied level by level rather than as one multi-index instruction because
 * aclcur_cfg_op1i takes exactly one index; successive single-index chains are
 * equivalent. OpAccessChain is pure — it reads no memory — so its result
 * depends only on its operands, which is what makes the dedup inside those
 * helpers sound here. (The same dedup on a load would NOT be sound.)
 *
 * still uncached, and called once per use: each call is a distinct
 * materialisation, so no caller may hold on to the result across a
 * re-materialisation.
 *
 * @return 0 on failure.
 * */
/** the id a chain roots on, for a root register.
 *
 * usually the register's ANCHOR: m_base for a ghost (a held pointer value),
 * else the register's own id (see aclcur_reg_base). a VARIABLE that HOLDS a
 * pointer is the exception: its anchor is the address of the storage, i.e. a
 * pointer-to-pointer, while a chain over it names the pointee — so it roots on
 * the pointer VALUE the variable carries. a Function-storage register's value
 * lives in SSA (`ACLCUR_FLAG0_REG_SCOPED`), which is what makes the load free.
 * */
/** 1 when the chain roots on the pointer VALUE the register carries, rather
 * than on its storage. */
static aclspv_bool_t s_regview_value_root(h_aclcur_t p_root, h_aclspv_ctx_t h_ctx) {
	const aclty_t* ae2f_restrict p_ty;

	unless(p_root)
		return 0;

	p_ty = aclty_find(p_root->m_ty, h_ctx);

	return (aclspv_bool_t)(p_ty && p_ty->m_class == ACLTY_PTR
			&& (p_root->m_flag0 & aclcur_flag0_reg(ACLCUR_FLAG0_REG_SCOPED))
			&& aclcur_reg_owns_storage(p_root->m_id, h_ctx));
}

static aclspv_id_t s_regview_base(h_aclcur_t p_root, h_aclspv_ctx_t h_ctx) {
	unless(p_root)
		return 0;

	if(s_regview_value_root(p_root, h_ctx))
		return aclcur_load_reg(p_root->m_id, h_ctx, 0);

	return aclcur_reg_base(p_root->m_id, h_ctx);
}

aclspv_id_t	aclcur_regview_addr(aclcur_regid_alias2_t c_reg, h_aclspv_ctx_t h_ctx) {
	aclspv_id_t idxs[ACLCUR_REGVIEW_CHAIN_MAX];
	aclspv_id_t tys[ACLCUR_REGVIEW_CHAIN_MAX];
	aclspv_wrd_t steps[ACLCUR_REGVIEW_CHAIN_MAX];
	aclspv_wrd_t nidx;
	aclspv_wrd_t bound;
	aclspv_id_t id_cur;
	h_aclcur_t p;
	h_aclcur_t p_self;
	h_aclcur_t p_src;
	CXCursor CUR;
	aclspv_id_t id_base;
	aclspv_wrd_t i;
	aclspv_wrd_t storage;
	/** the descent the argument plumbing recorded from its interface BLOCK,
	 * if any — see `aclcur_reg_t::m_id_native`. */
	aclspv_id_t id_native;
	const aclty_t* ae2f_restrict p_root_ty = 0;

	/** the view register whose address is requested. */
	ae2f_ifezerr(p_self = aclcur_get_node(c_reg, h_ctx))
		return 0;
	ae2f_ifnezerr_strict(p_self->m_class != ACLCUR_REG)
		return 0;

	/** capture the storage class now: the chain mint below grows the cursor
	 * arena, which would leave p_self dangling. every level shares the
	 * root's storage class. */
	storage	= p_self->m_d.m_reg.m_storage_class;

	/** ancestor walk: from this view up the ALIAS2 parent links,
	 * collecting each m_id_idx together with the type that step lands on —
	 * this view's own first, root-most last (reversed below). iterative,
	 * never recursive: call-stack safety. bounded by the cursor count (a
	 * cyclic parent chain would never terminate otherwise) and by
	 * ACLCUR_REGVIEW_CHAIN_MAX (the fixed accumulator). */
	nidx	= 0;
	bound	= h_ctx ? h_ctx->m_num_cursor : 0;
	id_cur	= c_reg;
	p	= 0;
	while(bound-- && nidx < ACLCUR_REGVIEW_CHAIN_MAX) {
		ae2f_ifezerr(p = aclcur_get_node(id_cur, h_ctx))
			return 0;
		ae2f_ifnezerr_strict(p->m_class != ACLCUR_REG)
			return 0;

		/** the root register (the var / parameter owning the storage) has
		 * no ALIAS2 flag: its m_addr is the pure-identity passthrough. */
		/** read the parent ONCE, from the node already in hand: the walk must
		 * not re-resolve by id, because nothing below may allocate and a
		 * re-fetch would ask a question this level has already answered. */
		if(!p->m_d.m_reg.m_d.m_ref.m_id)
			break;

		idxs[nidx]	= p->m_d.m_reg.m_id_idx;
		/** the type this step lands on is this level's own type. */
		tys[nidx]	= p->m_ty;
		/** the kind of step this level adds (MEMBER / ELEMENT / DEREF). */
		steps[nidx]	= p->m_d.m_reg.m_step;
		++nidx;
		id_cur		= p->m_d.m_reg.m_d.m_ref.m_id;
	}

	/** the walk must have stopped on a root: exhausting the bound (cyclic
	 * parent chain) or the accumulator (chain deeper than
	 * ACLCUR_REGVIEW_CHAIN_MAX) is a failure. */
	ae2f_ifezerr(p)
		return 0;
	ae2f_ifnezerr_strict(p->m_d.m_reg.m_d.m_ref.m_id != 0)
		return 0;

	/** the chain roots on the root register's ANCHOR, not its own id: m_base
	 * for a ghost (a held pointer value), else the register's own id (the
	 * real-register identity sentinel). see aclcur_reg_base(). re-fetched
	 * because everything below allocates. */
	ae2f_ifezerr(p = aclcur_get_node(id_cur, h_ctx))
		return 0;
	ae2f_ifezerr(id_base = s_regview_base(p, h_ctx))
		return 0;

	/** materializing this view's address references the root's storage, so
	 * ask for it explicitly: a Function-storage `&a[i]` emits no live load
	 * or explicit store through the view, and without this the root earns
	 * no OpVariable and the OpAccessChain below names an undefined base.
	 * this replaces the eager ALLOCATED propagation aclcur_reg_alias2 used
	 * to do — the request is now made exactly where the storage is
	 * actually needed. the node pointer above is re-fetched because the
	 * chain mint below allocates. */
	id_native = 0;

	{
		h_aclcur_t p_root = aclcur_get_node(id_cur, h_ctx);

		if(p_root) {
			/** a chain over the pointer VALUE it carries names no storage,
			 * so the VARIABLE is not demoted to memory by it. */
			unless(s_regview_value_root(p_root, h_ctx))
				aclcur_reg_box_alloc(id_cur, h_ctx);

			id_native = p_root->m_d.m_reg.m_id_native;
		}

		p_root_ty = aclty_find(p_root ? p_root->m_ty : 0, h_ctx);
	}

	for(i = 0; i < nidx; ++i) {
		/** idxs[]/tys[] were filled view-first: take them root-most
		 * first, pairing each index with its own landing type. */
		const aclspv_wrd_t J = nidx - 1 - i;
		const aclspv_id_t TY_ELEM = aclty_mk_ptr(
				tys[J]
				, (enum SpvStorageClass_)storage
				, h_ctx
				);
		aclspv_id_t		NEXT;
		/** the chain instruction this level appends: index the POINTEE, or —
		 * under a physical addressing model — step the POINTER itself. */
		aclspv_wrd_t		OP_CHAIN = SpvOpAccessChain;

		/** P0: only indexed steps (MEMBER / ELEMENT) are materialized, both
		 * as an OpAccessChain append. a DEREF step rebases the running
		 * address to the parent's pointer value and lands with the ghost
		 * work (P3). */
		ae2f_ifnezerr_strict(steps[J] != ACLCUR_REGVIEW_STEP_MEMBER
				&& steps[J] != ACLCUR_REGVIEW_STEP_ELEMENT)
			return 0;

		ae2f_ifezerr(TY_ELEM)
			return 0;

		/** the index must be kept alive by THIS chain.
		 *
		 * it rides in the op1i/op1ri immediate slot (m_o[1]), not in the
		 * operand slot, so those helpers reference only c_o0. for a
		 * dynamic subscript the index is an instruction of its own — the
		 * OpISub of `a[i - 1]` — and an unreferenced ACLCUR_OP2 is
		 * dropped by the emit pass (see EMIT_aclcur_op2's m_num_ref gate).
		 * the chain then names an id nothing defines.
		 *
		 * taken before the dedup inside those helpers, deliberately: on the
		 * dedup path an equivalent chain already exists and still needs its
		 * index alive. over-counting by one is harmless — m_num_ref only
		 * gates elision, and never being decremented here matches every
		 * other operand reference in the layer. */
		{
			const h_aclcur_t p_idx = idxs[J]
				? aclcur_get_node(idxs[J], h_ctx) : 0;

			if(p_idx)	(void)++p_idx->m_num_ref;
		}

		/** the POINTER this level indexes, when it indexes one: the root
		 * register's own type at the first level, and the type the previous
		 * level landed on otherwise. a step over it is pointer arithmetic. */
		{
			aclspv_id_t	id_ptee = 0;
			const aclty_t* p_ptee;

			if(0 == i) {
				if(p_root_ty && p_root_ty->m_class == ACLTY_PTR)
					id_ptee = p_root_ty->m_info.m_ptr.m_type;
			}
			else	id_ptee = tys[J + 1];

			p_ptee = id_ptee ? aclty_find(id_ptee, h_ctx) : 0;

			/** `OpAccessChain` indexes the POINTEE: right for a block, an
			 * array, a struct, and for the pointer's own element. a pointer
			 * to a VECTOR, a matrix or a scalar would be asked for its
			 * COMPONENT instead, which is not what `p[i]` means — so that
			 * step is POINTER ARITHMETIC, and only a PHYSICAL addressing
			 * model defines one: there the pointer has a size, its type
			 * carries the derived `ArrayStride`, and `OpPtrAccessChain`
			 * names the step. under LOGICAL a pointer is abstract, spir-v
			 * spells no step, and the operation is refused instead. */
			/** the landing type tells the two readings apart: a step lands on
			 * the pointer's OWN pointee, while indexing INTO the pointee —
			 * a vector's component, a matrix's column — lands on something
			 * else.
			 *
			 * a DEFAULT scalar pointee (`i32`, `f32`, ...) has no type NODE:
			 * its id is its type, so a null `p_ptee` here is the plain,
			 * steppable case and not a failure. */
			if(!id_native
					&& id_ptee
					&& steps[J] == ACLCUR_REGVIEW_STEP_ELEMENT
					&& tys[J] == id_ptee
					&& (!p_ptee
						|| (p_ptee->m_class != ACLTY_STRUCT
							&& p_ptee->m_class != ACLTY_ARR))) {
				aclcur_t	L;
				aclspv_bool_t	c_zero = 0;

				aclmemzero(&L, sizeof(L));

				if(idxs[J])
					L = aclcur_get_load(idxs[J], h_ctx);

				if((L.m_val_mask & ACLTRL_MASK_LTRL) == ACLTRL_MASK_LTRL
						&& L.m_val_lit.m_u64 == 0)
					c_zero = 1;

				/** `p[0]` IS `p`: no instruction at all, and the chain comes
				 * from the pointer it already names. */
				if(c_zero)
					continue;

				unless(s_aclcfg_get_ptrsz(h_ctx)) {
					err_puts("[aclcur::regview] this pointer's pointee is not an "
							"aggregate: indexing it would read the pointee's "
							"component instead of the next element, and stepping "
							"instead needs pointer arithmetic, which only a "
							"PHYSICAL addressing model defines. this context is "
							"LOGICAL: index a buffer whose pointee is an array "
							"or a struct");
					_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
					return 0;
				}

				/** the stride the pointer type carries has to be a NUMBER:
				 * a size only specialization knows names none. */
				{
					const aclconst_specsz SZ
						= aclty_getsize(id_ptee, h_ctx);

					unless(!SZ.m_id && SZ.m_lit.m_wrd) {
						const char MSG[] =
							"[aclcur::regview] this pointer steps by a size "
							"only specialization knows, so no ArrayStride "
							"can be derived for its type";

						p_src = aclcur_get_node(c_reg, h_ctx);
						CUR = p_src ? p_src->m_cur : clang_getNullCursor();

						acldiag_config_cursor(h_ctx, CUR
								, ACLSPV_DIAG_CODE_PHYSICAL_PTR_ARITH_UNSUPPORTED
								, MSG, (aclspv_wrd_t)(sizeof(MSG) - 1u));
						return 0;
					}
				}

				/** `PhysicalStorageBuffer64` reserves `OpPtrAccessChain` to
				 * pointers of its own storage class: a `StorageBuffer`
				 * pointer is addressed by its descriptor, not by its
				 * numeric address. */
				if(h_ctx->m_usrcfg.m_mdl_addr
						== (aclspv_wrd_t)SpvAddressingModelPhysicalStorageBuffer64
						&& storage
							!= (aclspv_wrd_t)SpvStorageClassPhysicalStorageBuffer) {
					const char MSG[] =
						"[aclcur::regview] under PhysicalStorageBuffer64 only "
						"a PhysicalStorageBuffer pointer can be stepped: this "
						"one names another storage class";

					p_src = aclcur_get_node(c_reg, h_ctx);
					CUR = p_src ? p_src->m_cur : clang_getNullCursor();

					acldiag_config_cursor(h_ctx, CUR
							, ACLSPV_DIAG_CODE_PHYSICAL_PTR_ARITH_UNSUPPORTED
							, MSG, (aclspv_wrd_t)(sizeof(MSG) - 1u));
					return 0;
				}

				OP_CHAIN = SpvOpPtrAccessChain;
			}
		}

		/** the first level's base is the root register's own id, which is
		 * not a value node (a register carries no VALUE flag); every later
		 * level's base is the previous chain's result, which is. */
		if(0 == i)
			NEXT = aclcur_cfg_op1ri(
						0
						, (enum SpvOp_)OP_CHAIN
						, TY_ELEM
						, id_base
						, idxs[J]
						, h_ctx
						);
		else
			NEXT = aclcur_cfg_op1i(
						0
						, (enum SpvOp_)OP_CHAIN
						, TY_ELEM
						, id_base
						, idxs[J]
						, h_ctx
						);

		ae2f_ifezerr(NEXT)
			return 0;

		id_base = NEXT;
	}

	return id_base;
}

aclconst_specsz	aclcur_regview_size(aclcur_regid_alias2_t c_reg, h_aclspv_ctx_t h_ctx) {
	ae2f_constexpr aclconst_specsz ZER = {0, };
	h_aclcur_t p;

	ae2f_ifezerr(p = aclcur_get_node(c_reg, h_ctx))
		return ZER;

	/** guard, mirroring resolve()/addr(): only a register node owns a type. */
	ae2f_ifnezerr_strict(p->m_class != ACLCUR_REG)
		return ZER;

	/** the view's storage is exactly one object of its own type. */
	return aclty_getsize(p->m_ty, h_ctx);
}

/** emit-time view chain: the OpAccessChain a view's load/store memory
 * operand needs, emitted as RAW WORDS into the current function body,
 * root-most level first.
 *
 * raw words, not aclcur_regview_addr's op-node: minting a node at emit
 * time appends it at (or reuses a slot behind) the cursor the emit pass
 * is currently on, so the OpAccessChain would either be emitted after the
 * OpLoad / OpStore that names it or not at all. appending the words
 * immediately before lands it in the right order. this is the same shape
 * the push-constant leaf hooks use (aclemit/fndecl/entp/args.c).
 *
 * every index is already emitted by the time a LOAD / STORE node runs:
 * the node that defines a dynamic subscript sits earlier in the cursor
 * order, and a view's index is kept referenced from creation
 * (aclcur_reg_view). so the chain never names an undefined id.
 *
 * @return ACLSPV_COMPILE_OK, or an error code.
 * */
static aclspv_compile_t	s_regview_chain(
		aclspv_id_t c_reg
		, aclspv_id_t* ae2f_restrict wr_ptr
		, h_aclspv_ctx_t h_ctx
		) {
	aclspv_id_t idxs[ACLCUR_REGVIEW_CHAIN_MAX];
	aclspv_id_t tys[ACLCUR_REGVIEW_CHAIN_MAX];
	aclspv_wrd_t steps[ACLCUR_REGVIEW_CHAIN_MAX];
	aclspv_wrd_t nidx;
	aclspv_wrd_t bound;
	aclspv_id_t id_cur;
	h_aclcur_t p;
	h_aclcur_t p_self;
	aclspv_id_t id_base;
	aclspv_wrd_t i;

	/** the view register whose chain is requested. */
	ae2f_ifezerr(p_self = aclcur_get_node(c_reg, h_ctx))
		return ACLSPV_COMPILE_UNHANDLED;
	ae2f_ifnezerr_strict(p_self->m_class != ACLCUR_REG)
		return ACLSPV_COMPILE_UNHANDLED;

	/** ancestor walk, exactly as aclcur_regview_addr's: view-first. */
	nidx	= 0;
	bound	= h_ctx ? h_ctx->m_num_cursor : 0;
	id_cur	= c_reg;
	p	= 0;
	while(bound-- && nidx < ACLCUR_REGVIEW_CHAIN_MAX) {
		ae2f_ifezerr(p = aclcur_get_node(id_cur, h_ctx))
			return ACLSPV_COMPILE_UNHANDLED;
		ae2f_ifnezerr_strict(p->m_class != ACLCUR_REG)
			return ACLSPV_COMPILE_UNHANDLED;

		if(!p->m_d.m_reg.m_d.m_ref.m_id)
			break;

		idxs[nidx]	= p->m_d.m_reg.m_id_idx;
		tys[nidx]	= p->m_ty;
		steps[nidx]	= p->m_d.m_reg.m_step;
		++nidx;
		id_cur		= p->m_d.m_reg.m_d.m_ref.m_id;
	}

	ae2f_ifezerr(p)
		return ACLSPV_COMPILE_UNHANDLED;
	ae2f_ifnezerr_strict(p->m_d.m_reg.m_d.m_ref.m_id != 0)
		return ACLSPV_COMPILE_UNHANDLED;

	/** the chain roots on the root register's ANCHOR: m_base for a ghost,
	 * else the register's own id. see aclcur_reg_base(). */
	ae2f_ifezerr(id_base = s_regview_base(p, h_ctx))
		return ACLSPV_COMPILE_UNHANDLED;

	for(i = 0; i < nidx; ++i) {
		const aclspv_wrd_t J = nidx - 1 - i;
		const aclspv_id_t TY_ELEM = aclty_mk_ptr(
				tys[J]
				, (enum SpvStorageClass_)p_self->m_d.m_reg.m_storage_class
				, h_ctx
				);
		aclspv_id_t id_nxt;

		/** only indexed steps are an OpAccessChain append; a DEREF step
		 * rebases to the parent's pointer value and lands with the ghost
		 * work (P3). */
		ae2f_ifnezerr_strict(steps[J] != ACLCUR_REGVIEW_STEP_MEMBER
				&& steps[J] != ACLCUR_REGVIEW_STEP_ELEMENT)
			return ACLSPV_COMPILE_UNHANDLED;

		ae2f_ifezerr(TY_ELEM)
			return ACLSPV_COMPILE_ALLOC_FAILED;

		ae2f_ifezerr(id_nxt = aclctx_newid(h_ctx))
			return ACLSPV_COMPILE_ALLOC_FAILED;

		ae2f_ifezerr(h_ctx->m_count.m_fnimpl = aclutil_emitx_5(
					&h_ctx->m_section.m_fnimpl
					, h_ctx->m_count.m_fnimpl
					, SpvOpAccessChain
					, TY_ELEM
					, id_nxt
					, id_base
					, idxs[J]
					)) return ACLSPV_COMPILE_ALLOC_FAILED;

		id_base	= id_nxt;
	}

	*wr_ptr	= id_base;
	return ACLSPV_COMPILE_OK;
}

aclspv_compile_t	aclcur_regview_emit_load(aclspv_id_t c_id, h_aclspv_ctx_t h_ctx) {
	return aclcur_regvar_emit_loadof(c_id, h_ctx, s_regview_chain, 0);
}

aclspv_compile_t	aclcur_regview_emit_load_explicit(aclspv_id_t c_id, h_aclspv_ctx_t h_ctx) {
	return aclcur_regvar_emit_loadof(c_id, h_ctx, s_regview_chain, 1);
}

aclspv_compile_t	aclcur_regview_emit_store(aclspv_id_t c_id, h_aclspv_ctx_t h_ctx) {
	return aclcur_regvar_emit_storeof(c_id, h_ctx, s_regview_chain, 0);
}

aclspv_compile_t	aclcur_regview_emit_store_explicit(aclspv_id_t c_id, h_aclspv_ctx_t h_ctx) {
	return aclcur_regvar_emit_storeof(c_id, h_ctx, s_regview_chain, 1);
}

aclspv_id_t aclcur_reg_view(
		CXCursor		c_cur,
		aclspv_id_t		c_parent,
		aclty_id_t		c_ty,
		aclspv_id_t		c_idx,
		aclspv_wrd_t		c_storage_class,
		aclspv_wrd_t		c_step,
		h_aclspv_ctx_t		h_ctx
		) {
	aclspv_id_t id;
	h_aclcur_t p;
	h_aclcur_t p_parent;
	aclspv_id_t idc;

	ae2f_ifezerr(p_parent = aclcur_get_node(c_parent, h_ctx))
		return 0;
	ae2f_ifnezerr_strict(p_parent->m_class != ACLCUR_REG)
		return 0;

	/** canonical dedup (D1): a register owns exactly one ALIAS2 parent, so
	 * the view of a given (parent, step, idx, ty) region is unique. the
	 * existing sibling is reused rather than duplicated — a correctness
	 * precondition for views as l-values (two nodes for one region would
	 * each carry their own m_val and diverge). the child list is walked by
	 * id and every node is re-fetched: aclcur_get_node does not allocate,
	 * so nothing moves under us mid-scan. */
	for(idc = p_parent->m_d.m_reg.m_id_child_head; idc; ) {
		h_aclcur_t pc = aclcur_get_node(idc, h_ctx);
		aclspv_id_t id_nxt;

		if(!pc || pc->m_class != ACLCUR_REG)
			break;

		/** read before the next re-fetch, so the walk survives any move. */
		id_nxt = pc->m_d.m_reg.m_id_child_nxt;

		if(aclcur_reg_is_view(idc, h_ctx)
		&& pc->m_d.m_reg.m_step == c_step
		&& pc->m_d.m_reg.m_id_idx == c_idx
		&& pc->m_ty == c_ty) {
			dbg_prefix();
			dbg_call(fprintf, (stderr
						, "[dedup] view reused: parent %u idx %u ty %u -> %u\n"
						, (unsigned)c_parent, (unsigned)c_idx
						, (unsigned)c_ty, (unsigned)idc));
			return idc;
		}

		idc = id_nxt;
	}

	/** the view is a compile-time node: it owns no storage and emits no
	 * instruction of its own, so its cursor is allocated in the skipped
	 * (c_toskip=1) path — it must not corrupt block extents. */
	ae2f_ifezerr(id = aclcur_cfg_node2(0, h_ctx, 1))
		return 0;
	ae2f_ifezerr(p = aclcur_get_node(id, h_ctx))
		return 0;

	p->m_class			= ACLCUR_REG;
	p->m_cur			= c_cur;
	p->m_ty				= c_ty;
	p->m_d.m_reg.m_storage_class	= c_storage_class;
	p->m_d.m_reg.m_in		= aclcur_regview_in().m_in;
	p->m_d.m_reg.m_id_idx		= c_idx;
	/** the step kind is explicit (D2): the chain materialization and the
	 * dedup identity both key on it, never on the parent's m_ty. */
	p->m_d.m_reg.m_step		= c_step;
	/** a view's own base is not consulted (the chain walk roots on the
	 * root register's base); 0 keeps the identity sentinel. */
	p->m_d.m_reg.m_base		= 0;

	/** NO SCOPED snapshot: a view's memory policy is resolved from its
	 * storage root on demand (aclcur_reg_needs_memory), never copied here.
	 * a copy would freeze the mode at creation — an address taken later
	 * would be missed, and the view would wrongly stay SSA. */

	/** the view's chain names m_id_idx: keep the index's definition alive
	 * from here on. the emit pass elides an unreferenced op, and the chain
	 * is only emitted later, at the view's load/store. a module constant
	 * has no cursor node and needs nothing. */
	{
		h_aclcur_t p_idx = c_idx ? aclcur_get_node(c_idx, h_ctx) : 0;

		if(p_idx)	(void)++p_idx->m_num_ref;
	}

	/** ALIAS2 link: parent-relative identity only; materialization is
	 * liveness-driven (see aclcur_reg_alias2). */
	ae2f_ifezerr(aclcur_reg_alias2(id, c_parent, h_ctx))
		return 0;

	return id;
}

/* ================================================================== */
/* Ghost registers (D6): a chain root anchored on a held pointer VALUE. */
/*                                                                    */
/* a ghost is a parentless DEREF view: it owns no storage and its m_base  */
/* is the pointer value a dereference yielded. its m_id is a fresh        */
/* compile-time handle, distinct from m_base, so aclcur_reg_base() can    */
/* tell the two apart.                                                    */
/* ================================================================== */

aclspv_id_t	aclcur_regghost_addr(aclspv_id_t c_reg, h_aclspv_ctx_t h_ctx) {
	/** identity: `&*p` is `p`. the held pointer value lives in m_base, and
	 * this is a pure, idempotent passthrough (unlike a view's m_addr). */
	return aclcur_reg_base(c_reg, h_ctx);
}

/** memory operand producer for a ghost's load/store: the held pointer value. */
static aclspv_compile_t	s_regghost_ptr(
		aclspv_id_t			c_reg,
		aclspv_id_t* ae2f_restrict	wr_ptr,
		h_aclspv_ctx_t			h_ctx
		) {
	const aclspv_id_t base = aclcur_reg_base(c_reg, h_ctx);

	ae2f_ifezerr(base)
		return ACLSPV_COMPILE_UNHANDLED;

	*wr_ptr = base;
	return ACLSPV_COMPILE_OK;
}

aclspv_compile_t	aclcur_regghost_emit_load(aclspv_id_t c_id, h_aclspv_ctx_t h_ctx) {
	return aclcur_regvar_emit_loadof(c_id, h_ctx, s_regghost_ptr, 0);
}

aclspv_compile_t	aclcur_regghost_emit_load_explicit(aclspv_id_t c_id, h_aclspv_ctx_t h_ctx) {
	return aclcur_regvar_emit_loadof(c_id, h_ctx, s_regghost_ptr, 1);
}

aclspv_compile_t	aclcur_regghost_emit_store(aclspv_id_t c_id, h_aclspv_ctx_t h_ctx) {
	return aclcur_regvar_emit_storeof(c_id, h_ctx, s_regghost_ptr, 0);
}

aclspv_compile_t	aclcur_regghost_emit_store_explicit(aclspv_id_t c_id, h_aclspv_ctx_t h_ctx) {
	return aclcur_regvar_emit_storeof(c_id, h_ctx, s_regghost_ptr, 1);
}

aclspv_id_t aclcur_reg_ghost(aclspv_id_t c_base, h_aclspv_ctx_t h_ctx) {
	h_aclcur_t p_base;
	const aclty_t* p_ty;
	aclspv_id_t c_poi;
	aclspv_wrd_t c_storage;
	aclspv_id_t id;
	aclspv_id_t c_anchor;
	aclspv_id_t c_base_reg;
	h_aclcur_t p;
	aclspv_wrd_t i;

	c_base_reg = c_base;

	ae2f_ifezerr(p_base = aclcur_get_node(c_base, h_ctx)) {
		/** the held value may be an ADDRESS or a parameter VALUE — a function
		 * parameter's value IS its OpFunctionParameter id, which the register
		 * carries as its ADDRESS (see aclcur_reg_t::m_id_addr). resolve it to
		 * the register that names it, which is what carries the type. */
		const aclspv_id_t c_reg = aclcur_reg_of_addr(c_base, h_ctx);

		ae2f_ifezerr(c_reg)
			return 0;
		ae2f_ifezerr(p_base = aclcur_get_node(c_reg, h_ctx))
			return 0;

		/** the value is that register's address; keep the REGISTER for the
		 * reference below, since the id names no node. */
		c_base_reg = c_reg;
	}

	/** the held value must be a pointer: its pointee is the ghost's own
	 * region type, its storage class the ghost's. */
	ae2f_ifezerr(p_ty = aclty_find(p_base->m_ty, h_ctx))
		return 0;

	ae2f_ifnezerr_strict(p_ty->m_class != ACLTY_PTR)
		return 0;

	c_poi		= p_ty->m_info.m_ptr.m_type;
	c_storage	= (aclspv_wrd_t)p_ty->m_info.m_ptr.m_storage;

	/** DEDUP on the ADDRESS, not on the pointer copy that wraps it. a
	 * register's result id already IS the pointer to its storage, so an
	 * `OpCopyObject <register>` (what `&x` and the entry point's argument
	 * load emit, both because a store needs a typed pointer VALUE) and the
	 * register name the same storage. keying on the register makes every
	 * dereference of one object share a ghost — and therefore one
	 * OpAccessChain node — instead of minting a copy per statement; the copies
	 * nobody refers to are then dropped by the emit pass.
	 *
	 * the ghost still HOLDS the value (m_base), not the address: ptrval of a
	 * ghost feeds nested dereferences and casts, which need a pointer value.
	 *
	 * a wrapped argument's pointer value is an OpAccessChain (member 0) and
	 * is deliberately NOT unwrapped: there the variable's own address has the
	 * wrapper's type, not the argument's. */
	c_anchor = c_base;
	{
		h_aclcur_t p_inner = aclcur_get_node(
				p_base->m_d.m_op.m_o[0], h_ctx);

		if(p_base->m_class == ACLCUR_OP1
				&& p_base->m_d.m_op.m_op == SpvOpCopyObject
				&& p_inner
				&& p_inner->m_class == ACLCUR_REG
				&& p_inner->m_d.m_reg.m_id_addr
					== p_base->m_d.m_op.m_o[0])
			c_anchor = p_base->m_d.m_op.m_o[0];
	}

	/** canonical dedup: one ghost per (held pointer value, pointee). a
	 * pointer value plus a pointee names one region, so two member accesses
	 * through the same pointer share one ghost and, with aclcur_reg_view's
	 * dedup, one MEMBER view. the scan is linear and does not allocate: a
	 * node handle stays valid across it. */
	for(i = 0; i < h_ctx->m_num_cursor; ++i) {
		h_aclcur_t pc = &s_get_buf(h_ctx)[i];

		if(!pc || !pc->m_id || pc->m_class != ACLCUR_REG)
			continue;
		if(aclcur_reg_box_kind(pc->m_id, h_ctx) != (aclspv_wrd_t)ACLCUR_BOX_KIND_GHOST)
			continue;
		if(pc->m_d.m_reg.m_base == c_anchor && pc->m_ty == c_poi)
			return pc->m_id;
	}

	ae2f_ifezerr(id = aclcur_cfg_node2(0, h_ctx, 1))
		return 0;
	ae2f_ifezerr(p = aclcur_get_node(id, h_ctx))
		return 0;

	p->m_class			= ACLCUR_REG;
	p->m_ty				= c_poi;
	p->m_d.m_reg.m_storage_class	= c_storage;
	p->m_d.m_reg.m_in		= aclcur_regghost_in().m_in;
	p->m_d.m_reg.m_base		= c_base;
	p->m_d.m_reg.m_step		= ACLCUR_REGVIEW_STEP_DEREF;

	/** aclcur_cfg_node2 above may have grown the cursor buffer and moved it,
	 * so the node handle taken at entry is stale: re-fetch it before use.
	 * (a handle is only stable while no cursor-allocating call runs.) */
	ae2f_ifezerr(p_base = aclcur_get_node(c_base_reg, h_ctx))
		return 0;

	/** the ghost's chain (and any view over it) names the held value later;
	 * keep its definition alive from here on — the emit pass elides an
	 * unreferenced op, and the chain is only emitted at the view's
	 * load/store. */
	(void)++p_base->m_num_ref;

	/** a ghost owns no storage but still carries a tracked value, and a store
	 * through it must still invalidate that value. it therefore projects an
	 * OBJECT like any other register — one of kind GHOST — whose root tracker
	 * holds the memo. that is what lets the ghost keep up with the box model
	 * without pretending to own storage. */
	{
		const aclcur_idx_t idx_box = aclcur_box_mint(
				(aclspv_wrd_t)ACLCUR_BOX_KIND_GHOST
				, c_storage, 0, h_ctx);

		ae2f_ifnezerr_strict(idx_box == ACLCUR_IDX_INVAL)
			return 0;

		ae2f_ifezerr(p = aclcur_get_node(id, h_ctx))
			return 0;

		p->m_d.m_reg.m_id_box = idx_box;

		{
			const aclcur_box_t* p_box = aclcur_box_at(idx_box, h_ctx);

			ae2f_ifezerr(p_box)
				return 0;

			p->m_d.m_reg.m_id_tracker = p_box->m_id_tracker;
		}
	}

	return id;
}

aclspv_id_t	aclcur_reg_ptrval(aclspv_id_t c_reg, h_aclspv_ctx_t h_ctx) {
	h_aclcur_t p;

	c_reg = aclcur_reg_resolve(c_reg, h_ctx);
	ae2f_ifezerr(c_reg)		return 0;
	ae2f_ifezerr(p = aclcur_get_node(c_reg, h_ctx))	return 0;
	ae2f_ifnezerr_strict(p->m_class != ACLCUR_REG)	return 0;

	/** D7: the register KIND decides, never `m_ty == ACLTY_PTR`. */
	if(aclcur_reg_is_view(c_reg, h_ctx))
		return p->m_d.m_reg.m_in.m_addr
				? p->m_d.m_reg.m_in.m_addr(c_reg, h_ctx)
				: 0;

	if(aclcur_reg_box_kind(c_reg, h_ctx) == (aclspv_wrd_t)ACLCUR_BOX_KIND_GHOST)
		return aclcur_reg_base(c_reg, h_ctx);

	return aclcur_load_reg(c_reg, h_ctx, 0);
}
