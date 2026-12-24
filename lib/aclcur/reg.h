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

#ifndef	aclcur_reg_h
#define aclcur_reg_h

#include "./flag0.h"
#include "./reg/id.h"
#include "./vtrack/id.h"
#include <aclty/common.h>

#include <aclconst/specsize.h>
#include <acltrl.h>

/** per-PROJECTION flags of a register. everything that describes STORAGE
 * (kind, storage class, SCOPED, MATMGR_ROW, ALLOCATED, the var/ptee memo, the
 * interface ADDRESS reading, the write generation) belongs to the box a
 * register names (lib/aclcur/box.h), and everything that describes a CACHED
 * VALUE belongs to a value tracker (lib/aclcur/vtrack.h). what remains here
 * is genuinely per-register: */
enum ACLCUR_FLAG0_REG_ {
	/** a destructor is reserved for this object. cleared when the object is
	 * moved from or passed by value, so the scope exit does not destroy it
	 * again. */
	ACLCUR_FLAG0_REG_DTOR,

	/** local to an inlined body's single-iteration loop scaffold.
	 *
	 * a register created while such a slice is being carved belongs to it:
	 * its parameter copy, its scratch, its result, its temporaries. its
	 * value returns to the slice header on the slice's OWN back edge, so it
	 * must never be carried by a phi of an enclosing loop — memory holds
	 * it, and memory is current. see aclemit_inline_is_local. */
	ACLCUR_FLAG0_REG_INLINE_SLICE,

	ACLCUR_FLAG0_REG_MAX
};

aclcur_flag0_tent(ACLCUR_FLAG0_REG_, aclcur_flag0_reg);


/**
 * the concrete interface of a register: how the emission layer
 * materializes it once the substrate has made every store/load
 * reference-known (nodes bound to registers, refcounts).
 *
 * each callback is invoked on the register's own interface, so the
 * register kind decides the emitted form (variable, parameter,
 * reference pointee, composite member view, ...). the three concrete
 * operations, invoked for every reference-known register:
 *
 * - emit / allocate:	m_emit_reg. allocate and emit the register's
 *			storage (OpVariable, OpFunctionParameter,
 *			pointee, parent aggregate, ...) before any of
 *			its nodes is emitted.
 *
 * - explicit load:	m_emit_load. emit the OpLoad of a LOAD node
 *			bound to this register.
 *
 * - explicit store:	m_emit_store. emit the OpStore of a STORE node
 *			bound to this register.
 *
 * m_addr / m_size provide the address and byte-size of the storage
 * the emission callbacks operate on (parent-relative for views).
 * m_load / m_store are the per-register-kind load/store semantics:
 * a pure ALIAS forwards to the register it resolves to, a view
 * computes parent-relative access through its m_addr.
 * */
typedef aclspv_bool_t	aclcur_reg_load_t(aclcur_regid_t c_reg, aclspv_vid_t c_newid, h_aclspv_ctx_t h_ctx);
typedef aclspv_bool_t	aclcur_reg_store_t(aclcur_regid_t c_reg, aclspv_vid_t c_val, h_aclspv_ctx_t h_ctx);
typedef aclspv_id_t	aclcur_reg_addr_t(aclcur_regid_t c_reg, h_aclspv_ctx_t h_ctx);
typedef aclconst_specsz	aclcur_reg_size_t(aclcur_regid_t c_reg, h_aclspv_ctx_t h_ctx);

typedef aclspv_compile_t	aclcur_reg_emit_t(aclcur_regid_t c, h_aclspv_ctx_t h_ctx);

/**
 * validate a register id and hand it back.
 *
 * A REGISTER IS ITS OWN OPERATION SUBJECT: there is no alias chain to flatten.
 * a view names the operand its LOAD / STORE references and projects its
 * parent's box directly, so nothing needs to walk a chain.
 *
 * returns 0 when c_reg is invalid or names a node that is not a register.
 * */
ae2f_ccpure aclcur_regid_t aclcur_reg_resolve(aclcur_regid_t c_reg, h_aclspv_ctx_t h_ctx);

/**
 * configure c_reg as a typed VIEW of the storage object owned by c_parent.
 *
 * sets the parent link (m_d.m_reg.m_d.m_ref.m_id = c_parent), makes c_reg
 * PROJECT the same object as its parent (m_id_box = c_parent->m_id_box), and
 * links c_reg into c_parent's child-view list (m_id_child_head /
 * m_id_child_nxt). "is this a view" is then aclcur_reg_is_view(), which reads
 * that parent link.
 *
 * it does NOT force c_parent to be materialized: materialization is
 * liveness-driven (see aclcur_regvar_emit_reg, which keeps a register
 * whose own or whose ALIAS2 descendant's storage is actually referenced
 * by a live load / explicit store). a view that never touches memory
 * leaves no OpVariable behind.
 *
 * the caller sets c_reg's type (m_ty, different from the parent's) and
 * its m_in callbacks (parent-relative access).
 *
 * returns c_reg, or 0 when either id is invalid / not a register.
 * */
aclcur_regid_t aclcur_reg_alias2(aclcur_regid_t c_reg, aclcur_regid_t c_parent, h_aclspv_ctx_t h_ctx);

/**
 * invalidate the per-branch tracking of c_reg's register:
 *
 * - the register itself and every ALIAS2 ancestor of it,
 *   because their aggregate no longer matches memory, and
 * - every ALIAS2 descendant view of it, because a sub-region
 *   of their aggregate was written.
 *
 * clears the tracker memo (value, literal, generations) for the subtree, so
 * every register viewing the written region reads through its tracker again.
 * */
void aclcur_reg_untrack(aclcur_regid_t c_reg, h_aclspv_ctx_t h_ctx);

aclspv_vid_t	aclcur_reg_addr(aclcur_regid_t c_reg, h_aclspv_ctx_t h_ctx);
aclconst_specsz	aclcur_reg_size(aclcur_regid_t c_reg, h_aclspv_ctx_t h_ctx);

/** the pointer a register is anchored on (m_base): the register's own id
 * (m_id) for a real register, or the held pointer VALUE for a ghost. this
 * is the anchor the view chain walk (aclcur_regview_addr) roots on, instead
 * of reading m_id directly. returns 0 on failure. */
aclspv_vid_t	aclcur_reg_base(aclcur_regid_t c_reg, h_aclspv_ctx_t h_ctx);

/** the pointer VALUE carried by a register — the SPIR-V id holding an
 * address, as opposed to m_addr which yields the address OF the register's
 * own storage. the single deref base rule (D7), keyed on the explicit
 * register kind:
 *
 * - ALIAS2 view: the view *is* an address (it owns no storage), so its
 *   m_addr hook is the value: one appended OpAccessChain. EMIT-TIME,
 *   APPENDING, NON-IDEMPOTENT by contract.
 * - ghost: the held pointer value m_base (identity, no opcode).
 * - any other register: aclcur_load_reg decides between emitting an OpLoad
 *   (a memory variable) and handing back the tracked value (a value / a
 *   function parameter, whose id is already the pointer in logical
 *   addressing).
 *
 * resolves an alias first. @return 0 on failure. */
aclspv_vid_t aclcur_reg_ptrval(aclcur_regid_t c_reg, h_aclspv_ctx_t h_ctx);


/** does c_reg's storage have to exist in memory — must a store reach it?
 *
 * resolves the view chain to the register owning the storage: a view's
 * policy is its ROOT's, never a snapshot, so an address taken after the
 * view was created still counts. true when the root's box is not
 * ACLCUR_FLAG0_BOX_SCOPED (its value is observable outside SSA) or is
 * ACLCUR_FLAG0_BOX_ALLOCATED (its address escaped). conservative (true)
 * when the register or its root cannot be resolved.
 *
 * resolved at emit time by aclcur_regvar_emit_storeof, so the answer is
 * independent of the order in which stores and address-of were carved. */
aclspv_bool_t	aclcur_reg_needs_memory(aclcur_regid_t c_reg, h_aclspv_ctx_t h_ctx);

/** does this register OWN the storage it names — i.e. is it a register an
 * OpVariable (or an interface variable) belongs to, rather than a view onto
 * another register's storage?
 *
 * THIS IS THE OWNED/VIEW SPLIT, in one place: a register owns storage exactly
 * when the box it names is ACLCUR_BOX_KIND_VAR. a ghost names a
 * ACLCUR_BOX_KIND_GHOST box (a pointer VALUE it does not own) and a parameter
 * a ACLCUR_BOX_KIND_PARAM box (its value, not its storage). false when the
 * node is not a register or cannot be resolved. */
ae2f_ccpure aclspv_bool_t	aclcur_reg_owns_storage(
		aclcur_regid_t		c_reg,
		h_aclspv_ctx_t	h_ctx);

/** is c_reg a VIEW of another register's object — a member/element/deref step
 * laid over storage someone else owns?
 *
 * the answer is its PARENT LINK: aclcur_reg_alias2 is the only producer of a
 * view, and it always records the parent.
 *
 * false for an owner (no parent) and for a ghost (a chain anchor on a pointer
 * VALUE, which has no parent register either). */
ae2f_ccpure aclspv_bool_t	aclcur_reg_is_view(
		aclcur_regid_t			c_reg,
		const x_aclspv_ctx* ae2f_restrict	h_ctx);

/** the VAR c_reg writes into (the register whose box is ACLCUR_BOX_KIND_VAR),
 * or 0 when it names none.
 *
 * a variable answers with itself, a view with its root, and a ghost with the
 * variable its held pointer value names. that is the identity a store
 * invalidates by, and the reason the value flow needs no type or
 * storage-class guess: two registers name the same object exactly when their
 * var is the same id.
 *
 * 0 means "no object this compiler can name": a ghost over a pointer
 * parameter, a pointer read back from memory, a value with no storage at all.
 * a write through one of those has to be treated conservatively. */
aclspv_vid_t	aclcur_reg_var(aclcur_regid_t c_reg, h_aclspv_ctx_t h_ctx);

/** is the value cached on c_reg still current?
 *
 * a cached value carries the write generations it was taken at (its var's,
 * plus the alias generation), so this is two compares — no walk, no per-store
 * invalidation pass over the cursor buffer. */
aclspv_bool_t	aclcur_reg_val_current(
		aclcur_regid_t		c_reg,
		const x_aclspv_ctx*	ae2f_restrict h_ctx
		);

/** record that a pointer value naming `c_ptee` was stored into c_reg (0:
 * unknown). two different answers leave the register unnamed, which is the
 * conservative side: its pointer value no longer names any single var. */
void	aclcur_reg_ptr_var_store(
		aclcur_regid_t		c_reg,
		aclspv_vid_t		c_ptee,
		h_aclspv_ctx_t		h_ctx
		);

/** the var a pointer VALUE names (aclcur_reg_var's value-side twin). 0 when
 * the value cannot be followed: a constant, a pointer parameter, a pointer
 * read back from memory nobody recorded. */
aclspv_vid_t	aclcur_value_var(aclspv_vid_t c_val, h_aclspv_ctx_t h_ctx);

/** the register whose ADDRESS is `c_addr`, or 0.
 *
 * an address is a SPIR-V id and may be SHARED (an entry point's argument
 * register and the parameter bound to the same OpFunctionParameter), so this
 * scans and prefers the register that OWNS the storage — a
 * ACLCUR_BOX_KIND_VAR box — over a parameter that merely names it. */
aclcur_regid_t	aclcur_reg_of_addr(aclspv_vid_t c_addr, h_aclspv_ctx_t h_ctx);

/** mark c_reg's cached value as taken NOW (after a store or a load filled
 * it), so it stays current until the var is written again. */
void	aclcur_reg_val_mark(aclcur_regid_t c_reg, h_aclspv_ctx_t h_ctx);

/** record that a write landed in c_var (0: a var this compiler cannot name,
 * i.e. one that may be any of them). every cached value of that var is stale
 * from here on. */
void	aclcur_reg_gen_wrote(aclspv_vid_t c_var, h_aclspv_ctx_t h_ctx);

/** the kind of a single view step: how an ALIAS2 view derives from its
 * parent. stored explicitly on the view (m_step) rather than derived from
 * the parent's m_ty, which cannot distinguish a pointer value from a
 * pointer slot. */
enum aclcur_regview_step {
	/** struct/union member: append m_id_idx via OpAccessChain. */
	ACLCUR_REGVIEW_STEP_MEMBER = 0,
	/** array/vector element: append m_id_idx via OpAccessChain. */
	ACLCUR_REGVIEW_STEP_ELEMENT,
	/** pointer dereference: rebase to the parent's pointer value; m_id_idx
	 * is unused. */
	ACLCUR_REGVIEW_STEP_DEREF
};

typedef struct aclcur_reg {
	struct {
		aclcur_reg_load_t*	m_load;
		aclcur_reg_store_t*	m_store;
		aclcur_reg_addr_t*	m_addr;

		/** m_addr contract, per register kind:
		 *
		 * - var (root): PURE IDENTITY. returns the register's own id — an
		 *   OpVariable / OpFunctionParameter result id is already
		 *   `pointer<SC, T>` to its storage — and has no side effects; it
		 *   may be called any number of times.
		 *
		 * - ALIAS2 view: EMIT-TIME, APPENDING, NON-IDEMPOTENT. each call
		 *   appends one OpAccessChain to the current function body
		 *   (m_section.m_fnimpl) and mints a new result id (h_ctx->m_id++).
		 *   NEVER cache its result and never call it twice for a single
		 *   use: the second call is a second opcode, and re-using one id
		 *   across a dominating re-materialization would violate dominance.
		 *
		 * the ADDRESS OF A VARIABLE is its id; a chain over one is
		 * aclcur_regview_addr's, which roots on that id (or on the pointer
		 * VALUE a variable carries, see s_regview_base), and materialises
		 * `OpPtrAccessChain` under a physical model. */
		aclcur_reg_size_t*	m_size;

		/** EXPLICIT EMISSIONS */
		aclcur_reg_emit_t	*m_emit_reg, *m_emit_load, *m_emit_load_explicit
					, *m_emit_store, *m_emit_store_explicit;
	} m_in;

	union {
		struct {
			aclcur_regid_t m_id;
		} m_ref;
	} m_d;

	/** the value tracker of THIS register: a root tracker (ACLCUR_VTRACK) for
	 * a register that owns storage, a ghost, or a parameter, the sub-path
	 * tracker under its parent's for a view. stamped at CREATION
	 * (aclcur_cfg_reg1 / aclcur_reg_alias2), so aclcur_reg_tracker is a pure
	 * field read: O(1), never allocates, and therefore safe to call from
	 * inside a carve walk. the memo itself lives on the tracker, never here. */
	aclcur_vtrackid_t	m_id_tracker;

	/** head of the singly-linked list of this register's ALIAS2 child views. */
	aclcur_regid_t	m_id_child_head;

	/** next ALIAS2 sibling view sharing the same parent register. */
	aclcur_regid_t	m_id_child_nxt;

	/** the single element/member index this ALIAS2 register adds to its
	 * parent. the view CHAIN is implicit in the ALIAS2 parent links. */
	aclspv_vid_t	m_id_idx;

	/** the step kind (enum aclcur_regview_step) this ALIAS2 register adds
	 * to its parent: MEMBER / ELEMENT append m_id_idx via OpAccessChain;
	 * DEREF rebases to the parent's pointer value (and leaves m_id_idx
	 * unused). stored explicitly rather than derived from the parent's
	 * m_ty — the latter cannot tell a pointer value from a pointer slot. */
	aclspv_wrd_t	m_step;

	/** see enum SpvStorageClass_ */
	aclspv_wrd_t m_storage_class;

	/** NOTE: the ADDRESS moved to the OBJECT (aclcur_box_t::m_id_addr). an
	 * address names STORAGE, and every register projecting one object shares
	 * it — an entry point's argument register and the parameter bound to the
	 * same OpFunctionParameter name one address. ask
	 * aclcur_reg_box_addr(); keep m_id for the node's identity, which is never
	 * emitted.
	 *
	 * the var / ptee caches moved there too
	 * (aclcur_box_t::m_id_var / m_id_ptee, gated by
	 * ACLCUR_FLAG0_BOX_VAR_RESOLVED / _PTR_VAR). both answer "which storage
	 * does this name", which is a fact about the object, not about the
	 * register projecting it — and a per-register copy let two views of one
	 * object disagree. ask aclcur_reg_box_var() / aclcur_reg_box_ptee(). */

	/** the ALIAS2 view of member 0 of the storage the register's m_id
	 * OpVariable was declared with, when that storage is the frontend's
	 * wrapped argument idiom and differs from the register's logical m_ty
	 * (a storage-buffer / workgroup argument: m_ty is `ptr<SC,T>` or the
	 * array `T[]` while the variable is `ptr<SC, struct{ T }>` /
	 * `ptr<SC, struct{ T[] }>`).
	 *
	 * the view's chain IS the pointer value the argument denotes (one
	 * OpAccessChain selecting member 0), and its m_ty is member 0's type —
	 * which is also the intermediate type of a two-level subscript chain.
	 * the register's own emit_load (args.c) and the subscript
	 * classification (aclexpr_sub_elm_ty) read it; every logical-type
	 * consumer keeps reading m_ty.
	 *
	 * 0 means "no wrapper": the register's address is its m_id verbatim
	 * (an Input/Output argument, or any plain register). */
	aclspv_vid_t	m_id_native;

	/** the pointer a register is anchored on, read by the chain walk
	 * (aclcur_regview_addr / aclcur_reg_base) in place of the register's
	 * own id.
	 *
	 * - real register (var / parameter / plain): 0, an identity sentinel
	 *   meaning "the register's own id (m_id) IS its base". it is stored as
	 *   a sentinel rather than a copy because m_id is reassigned to a
	 *   shared OpVariable result id by the entry-point argument idiom
	 *   (aclemit/fndecl/entp/args.c); a copy would go stale.
	 * - ghost register (a ACLCUR_BOX_KIND_GHOST box): nonzero, the held pointer
	 *   VALUE this register is a view over; distinct from m_id.
	 *
	 * see aclcur_reg_base(). */
	aclspv_vid_t	m_base;

	/** the PHYSICAL INDEX of the storage object this register names (its box).
	 * every register names one — an owned register its own box, a view its
	 * parent's, a ghost the box for the pointer VALUE it holds. ACLCUR_IDX_INVAL
	 * only before the box is stamped (and never for a configured register).
	 *
	 * an INDEX, not an id: the box is a node of this same cursor buffer, and
	 * the buffer is append-only for a function's lifetime, so an index is a
	 * stable identity that needs no hash probe to resolve. every register
	 * viewing one object names the same index. */
	aclcur_idx_t	m_id_box;
} aclcur_reg_t;

/**
 * create a register node bound to a cursor.
 *
 * c_cur is the cursor it represents (dedup key), c_ty its type,
 * c_storage_class see enum SpvStorageClass_.
 * when c_in_opt is nonzero its m_in (the emission interface) is copied
 * onto the new register; otherwise it carries no emission interface of its
 * own and is skipped by aclcur_emit().
 *
 * returns the new register id, or 0 on failure.
 * */
aclcur_regid_t aclcur_cfg_reg1(
		aclcur_regid_t		c_varid_opt,
		CXCursor		c_cur,
		aclty_id_t		c_ty,
		aclspv_wrd_t		c_storage_class,
		const aclcur_reg_t*	c_in_opt,
		h_aclspv_ctx_t		h_ctx
		);

ae2f_inline_f static aclcur_regid_t aclcur_cfg_reg(
		CXCursor		c_cur,
		aclty_id_t		c_ty,
		aclspv_wrd_t		c_storage_class,
		const aclcur_reg_t*	c_in_opt,
		h_aclspv_ctx_t		h_ctx
		) {
	return aclcur_cfg_reg1(0, c_cur, c_ty, c_storage_class, c_in_opt, h_ctx);
}

#endif
