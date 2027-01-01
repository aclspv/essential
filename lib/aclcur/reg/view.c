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
#include <ae2f/cc/tail.h>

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
 * usually the register's box ADDRESS (see aclcur_reg_base). a VARIABLE that
 * HOLDS a pointer is the exception: its address is the storage of the
 * variable, i.e. a pointer-to-pointer, while a chain over it names the pointee
 * — so it roots on the pointer VALUE the variable carries. a Function-storage
 * register's value lives in SSA (`ACLCUR_FLAG0_BOX_SCOPED`), which is what
 * makes the load free.
 * */
/** 1 when the chain roots on the pointer VALUE the register carries, rather
 * than on its storage. */
/** 1 when the chain roots on the pointer VALUE the register carries, rather
 * than on its storage. */
static aclspv_bool_t s_regview_value_root(h_aclcur_t p_root, h_aclspv_ctx_t h_ctx) {
	const aclty_t* ae2f_restrict p_ty;

	unless(p_root)
		return 0;

	p_ty = aclty_find(p_root->m_ty, h_ctx);

	return (aclspv_bool_t)(p_ty && p_ty->m_class == ACLTY_PTR
			&& aclcur_reg_box_scoped(p_root->m_id, h_ctx)
			&& aclcur_reg_owns_storage(p_root->m_id, h_ctx));
}

static aclspv_id_t s_regview_base(h_aclcur_t p_root, h_aclspv_ctx_t h_ctx) {
	unless(p_root)
		return 0;

	if(s_regview_value_root(p_root, h_ctx))
		return aclcur_load_reg(p_root->m_id, h_ctx, 0);

	return aclcur_reg_base(p_root->m_id, h_ctx);
}

aclcur_regid_t	aclcur_regview_addr(aclcur_regid_alias2_t c_reg, h_aclspv_ctx_t h_ctx) {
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

	/** the chain roots on the root register's ADDRESS (or its pointer VALUE,
	 * see s_regview_base). see aclcur_reg_base(). re-fetched because
	 * everything below allocates. */
	ae2f_ifezerr(p = aclcur_get_node(id_cur, h_ctx))
		return 0;
	ae2f_ifezerr(id_base = s_regview_base(p, h_ctx))
		return 0;

	/** when the root-most step is DEREF, the chain roots on the pointer VALUE
	 * the root carries (the pointer itself), whatever the root's own storage
	 * anchor would be (a non-scoped pointer parameter's is its OpVariable). */
	if(nidx && steps[nidx - 1] == (aclspv_wrd_t)ACLCUR_REGVIEW_STEP_DEREF) {
		ae2f_ifezerr(id_base = aclcur_reg_ptrval(p->m_id, h_ctx))
			return 0;
	}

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
			 * so the VARIABLE is not demoted to memory by it — and every
			 * level's pointer type is in the pointer's own storage class,
			 * which is not the storage class of the variable holding it (a
			 * Function variable may hold a `ptr<StorageBuffer, T>`). */
			if(s_regview_value_root(p_root, h_ctx)) {
				const aclty_t* ae2f_restrict p_val_ty
					= aclty_find(p_root->m_ty, h_ctx);

				if(p_val_ty && p_val_ty->m_class == ACLTY_PTR)
					storage = (aclspv_wrd_t)p_val_ty->m_info.m_ptr.m_storage;
			}
			else
				aclcur_reg_box_alloc(id_cur, h_ctx);

			id_native = p_root->m_d.m_reg.m_id_native;
		}

		p_root_ty = aclty_find(p_root ? p_root->m_ty : 0, h_ctx);
	}

	for(i = 0; i < nidx; ++i) {
		/** idxs[]/tys[] were filled view-first: take them root-most
		 * first, pairing each index with its own landing type. */
		const aclspv_wrd_t J = nidx - 1 - i;
		aclspv_id_t		TY_ELEM;
		aclspv_id_t		NEXT;
		/** the chain instruction this level appends: index the POINTEE, or —
		 * under a physical addressing model — step the POINTER itself. */
		aclspv_wrd_t		OP_CHAIN = SpvOpAccessChain;

		/** a DEREF step indexes nothing: the running address IS the pointer
		 * value the chain already roots on (s_regview_base). */
		if(steps[J] == (aclspv_wrd_t)ACLCUR_REGVIEW_STEP_DEREF)
			continue;

		/** only indexed steps (MEMBER / ELEMENT) are materialized, both as an
		 * OpAccessChain append. */
		ae2f_ifnezerr_strict(steps[J] != ACLCUR_REGVIEW_STEP_MEMBER
				&& steps[J] != ACLCUR_REGVIEW_STEP_ELEMENT)
			return 0;

		ae2f_ifezerr(TY_ELEM = aclty_mk_ptr(
					tys[J]
					, (enum SpvStorageClass_)storage
					, h_ctx))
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
				aclcur_lit_t	L = {0, };
				aclspv_bool_t	c_zero = 0;

				if(idxs[J])
					L = aclcur_get_load_lit(idxs[J], h_ctx);

				if((L.m_mask & ACLTRL_MASK_LTRL) == ACLTRL_MASK_LTRL
						&& L.m_lit.m_u64 == 0)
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

	/** the chain roots on the root register's ADDRESS (or its pointer VALUE,
	 * see s_regview_base). see aclcur_reg_base(). */
	ae2f_ifezerr(id_base = s_regview_base(p, h_ctx))
		return ACLSPV_COMPILE_UNHANDLED;

	/** when the root-most step is DEREF, the chain roots on the pointer VALUE
	 * the root carries (the pointer itself). */
	if(nidx && steps[nidx - 1] == (aclspv_wrd_t)ACLCUR_REGVIEW_STEP_DEREF) {
		ae2f_ifezerr(id_base = aclcur_reg_ptrval(p->m_id, h_ctx))
			return ACLSPV_COMPILE_UNHANDLED;
	}

	/** the chain's storage class: the pointer's pointee class when the root
	 * is a pointer VALUE (a variable may hold a `ptr<SC, T>`), else the
	 * view's own class. */
	{
		aclspv_wrd_t c_storage = p_self->m_d.m_reg.m_storage_class;

		if(s_regview_value_root(p, h_ctx)) {
			const aclty_t* ae2f_restrict p_val_ty
				= aclty_find(p->m_ty, h_ctx);

			if(p_val_ty && p_val_ty->m_class == ACLTY_PTR)
				c_storage = (aclspv_wrd_t)p_val_ty->m_info.m_ptr.m_storage;
		}

		for(i = 0; i < nidx; ++i) {
			const aclspv_wrd_t J = nidx - 1 - i;
			aclspv_id_t TY_ELEM;
			aclspv_id_t id_nxt;

		/** a DEREF step indexes nothing: the running address IS the pointer
		 * value the chain already roots on (s_regview_base). */
		if(steps[J] == (aclspv_wrd_t)ACLCUR_REGVIEW_STEP_DEREF)
			continue;

		/** only indexed steps are an OpAccessChain append. */
		ae2f_ifnezerr_strict(steps[J] != ACLCUR_REGVIEW_STEP_MEMBER
				&& steps[J] != ACLCUR_REGVIEW_STEP_ELEMENT)
			return ACLSPV_COMPILE_UNHANDLED;

		ae2f_ifezerr(TY_ELEM = aclty_mk_ptr(
					tys[J]
					, (enum SpvStorageClass_)c_storage
					, h_ctx))
			return ACLSPV_COMPILE_ALLOC_FAILED;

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
	}

	*wr_ptr	= id_base;
	return ACLSPV_COMPILE_OK;
}

aclspv_compile_t	aclcur_regview_emit_load(aclcur_regid_t c_id, h_aclspv_ctx_t h_ctx) {
	return aclcur_regvar_emit_loadof(c_id, h_ctx, s_regview_chain, 0);
}

aclspv_compile_t	aclcur_regview_emit_load_explicit(aclcur_regid_t c_id, h_aclspv_ctx_t h_ctx) {
	return aclcur_regvar_emit_loadof(c_id, h_ctx, s_regview_chain, 1);
}

aclspv_compile_t	aclcur_regview_emit_store(aclcur_regid_t c_id, h_aclspv_ctx_t h_ctx) {
	return aclcur_regvar_emit_storeof(c_id, h_ctx, s_regview_chain, 0);
}

aclspv_compile_t	aclcur_regview_emit_store_explicit(aclcur_regid_t c_id, h_aclspv_ctx_t h_ctx) {
	return aclcur_regvar_emit_storeof(c_id, h_ctx, s_regview_chain, 1);
}

aclcur_regid_t aclcur_reg_view(
		CXCursor		c_cur,
		aclcur_regid_t		c_parent,
		aclty_id_t		c_ty,
		aclspv_vid_t		c_idx,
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
/* Pointer-value holders and DEREF views.                             */
/*                                                                    */
/* a pointer VALUE is an SSA id. a DEREF view projects the storage it      */
/* names: it is an ordinary view whose step is DEREF, parented on the      */
/* REGISTER that holds that pointer value. a register that is not a        */
/* parameter or a pointer variable gets an SSA value register made for it, */
/* so every deref goes through a register.                               */
/* ================================================================== */

/** the register that holds the pointer VALUE c_val.
 *
 * c_val may already be a register's id, a pointer parameter's address, or
 * the `OpCopyObject <register>` that `&x` / the argument load wrap the
 * address in — all of those answer with an existing register. a computed
 * value (an arithmetic result, a call result) gets a fresh SSA value
 * register: Function-storage SCOPED, its memo holds the value and no store
 * is ever emitted for it. */
aclcur_regid_t aclcur_reg_ptrval_reg(
		aclspv_vid_t	c_val,
		aclspv_wrd_t	c_ty_ptr,
		h_aclspv_ctx_t	h_ctx
		) {
	h_aclcur_t p;
	aclspv_id_t id;
	aclcur_idx_t idx_box;
	aclspv_vid_t c_anchor;

	if(!c_val)
		return 0;

	/** the value IS a register. */
	ae2f_ifezerr(p = aclcur_get_node(c_val, h_ctx)) {
		/** or the ADDRESS of one (a parameter value / variable address). */
		const aclspv_id_t c_reg = aclcur_reg_of_addr(c_val, h_ctx);

		return c_reg;
	}

	if(p->m_class == ACLCUR_REG)
		return c_val;

	/** `OpCopyObject <register>` that copies a pointer VALUE register's value:
	 * the register inside is the holder. an address-of (`&x`) copies x's
	 * ADDRESS, whose register is x itself (a value, not a pointer): that one
	 * is a computed pointer value, not a holder. */
	c_anchor = c_val;
	if(p->m_class == ACLCUR_OP1
			&& p->m_d.m_op.m_op == SpvOpCopyObject) {
		h_aclcur_t p_in;
		const aclspv_id_t c_o = p->m_d.m_op.m_o[0];

		p_in = aclcur_get_node(c_o, h_ctx);
		if(p_in && p_in->m_class == ACLCUR_REG
				&& p_in->m_ty == c_ty_ptr
				&& aclcur_reg_box_addr(c_o, h_ctx) == c_o)
			c_anchor = c_o;
	}
	if(c_anchor != c_val)
		ae2fcc_tail_f return aclcur_reg_ptrval_reg(c_anchor, c_ty_ptr, h_ctx);

	/** a computed pointer value: mint an SSA value register for it. dedup on
	 * (value, ty) so the same computed value gets one holder. */
	{
		aclspv_wrd_t i;

		for(i = 0; i < h_ctx->m_num_cursor; ++i) {
			const h_aclcur_t q = aclcur_get_node_idx(i, h_ctx);

			if(!q || q->m_class != ACLCUR_REG)
				continue;
			if(aclcur_reg_is_view(q->m_id, h_ctx))
				continue;
			if(q->m_ty != c_ty_ptr)
				continue;
			if(aclcur_reg_memo_val(q->m_id, h_ctx) == c_val
					&& aclcur_reg_memo_tracked(q->m_id, h_ctx))
				return q->m_id;
		}
	}

	ae2f_ifezerr(id = aclcur_cfg_node2(0, h_ctx, 1))
		return 0;
	ae2f_ifezerr(p = aclcur_get_node(id, h_ctx))
		return 0;

	p->m_class			= ACLCUR_REG;
	p->m_ty				= c_ty_ptr;
	p->m_cur			= clang_getNullCursor();
	p->m_d.m_reg.m_storage_class	= (aclspv_wrd_t)SpvStorageClassFunction;
	p->m_d.m_reg.m_in		= aclcur_regvar_in().m_in;

	idx_box = aclcur_box_mint(
			(aclspv_wrd_t)ACLCUR_BOX_KIND_VAR
			, (aclspv_wrd_t)SpvStorageClassFunction
			, 1
			, h_ctx);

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

	/** keep the value alive (an unreferenced op is elided), and take the
	 * value and its literal fold into the memo. */
	{
		h_aclcur_t p_val = aclcur_get_node(c_val, h_ctx);
		const aclcur_lit_t c_lit = aclcur_get_load_lit(c_val, h_ctx);

		if(p_val)
			(void)++p_val->m_num_ref;

		aclcur_reg_memo_track(id, c_val, c_lit.m_lit, c_lit.m_mask, h_ctx);
	}

	return id;
}

/** a DEREF view: the storage the pointer VALUE c_base names.
 *
 * its type is the pointer's pointee, its storage class the pointer's; its
 * parent is the register holding that pointer value. the address of the view
 * is the pointer value itself (a DEREF step appends no chain instruction),
 * so `&*p` is `p`. */
aclcur_regid_t aclcur_reg_deref(aclspv_vid_t c_base, h_aclspv_ctx_t h_ctx) {
	h_aclcur_t p_base;
	const aclty_t* p_ty;
	aclspv_id_t c_poi;
	aclspv_wrd_t c_storage;
	aclspv_id_t c_ty_ptr;
	aclspv_id_t c_holder;
	aclspv_id_t c_ptrval;

	c_ptrval = c_base;
	ae2f_ifezerr(p_base = aclcur_get_node(c_base, h_ctx)) {
		/** the held value may be an ADDRESS or a parameter VALUE — a function
		 * parameter's value IS its OpFunctionParameter id, which the register
		 * carries as its ADDRESS (see aclcur_box_t::m_id_addr). resolve it to
		 * the register that names it, which is what carries the type. */
		const aclspv_id_t c_reg = aclcur_reg_of_addr(c_base, h_ctx);

		ae2f_ifezerr(c_reg)
			return 0;
		ae2f_ifezerr(p_base = aclcur_get_node(c_reg, h_ctx))
			return 0;
		c_ptrval = c_reg;
	}

	/** the held value must be a pointer: its pointee is the view's own type,
	 * its storage class the view's. */
	ae2f_ifezerr(p_ty = aclty_find(p_base->m_ty, h_ctx))
		return 0;

	ae2f_ifnezerr_strict(p_ty->m_class != ACLTY_PTR)
		return 0;

	c_ty_ptr	= p_base->m_ty;
	c_poi		= p_ty->m_info.m_ptr.m_type;
	c_storage	= (aclspv_wrd_t)p_ty->m_info.m_ptr.m_storage;

	ae2f_ifezerr(c_holder = aclcur_reg_ptrval_reg(c_ptrval, c_ty_ptr, h_ctx))
		return 0;

	ae2f_ifezerr(c_holder = aclcur_reg_view(
				clang_getNullCursor()
				, c_holder
				, c_poi
				, 0
				, c_storage
				, ACLCUR_REGVIEW_STEP_DEREF
				, h_ctx))
		return 0;

	return c_holder;
}

aclspv_vid_t	aclcur_reg_ptrval(aclcur_regid_t c_reg, h_aclspv_ctx_t h_ctx) {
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

	return aclcur_load_reg(c_reg, h_ctx, 0);
}
