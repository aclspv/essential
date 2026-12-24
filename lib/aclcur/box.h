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

/** @file aclcur/box.h
 * the STORAGE OBJECT: the half of a register that OWNS memory.
 *
 * WHY A SEPARATE NODE. an ACLCUR_REG used to carry two unrelated roles at
 * once — it OWNS storage (an OpVariable, a parameter's address, its value
 * tracker, its allocation request) and it VIEWS storage (a step kind and an
 * index into another register's object). telling them apart at every use site
 * needed three flags, `ACLCUR_FLAG0_REG_ALIAS`, `_ALIAS2` and `_ALLOCATED`, and
 * every invariant had to be restated in terms of "is this a root or a view".
 *
 * a BOX is that first role on its own: one per storage OBJECT, shared by every
 * register that projects it. a REG then names its box by PHYSICAL INDEX
 * (aclcur_idx_t into the cursor buffer), or ACLCUR_IDX_INVAL when it projects
 * nothing of its own — which is exactly what "an alias" used to mean.
 *
 * NOT A VTRACK. a tracker memoizes ONE path hop of ONE object and nests to
 * mirror a struct/array shape. a box is the object those hops describe, and it
 * is reached through a total, immediate index rather than a tree walk. keeping
 * them separate is what lets a tracker tree describe sub-objects without
 * becoming the identity of the object itself.
 *
 * NOT EMITTED. like a tracker, a box owns no instruction of its own: the
 * storage it describes is emitted through the interface it carries
 * (`m_in.m_emit_reg`) when, and only when, liveness asks for it.
 * */

#ifndef	aclcur_box_h
#define	aclcur_box_h

#include <acldef.h>
#include <aclconst/specsize.h>
#include "../aclcur.h"
#include "./flag0.h"
#include "./reg.h"
#include "./box/id.h"
#include "./vtrack/id.h"

/** a box is addressed by its PHYSICAL INDEX in the cursor buffer, so nothing
 * here needs an id. the index of a register's box is carried in
 * aclcur_reg_t::m_id_box. */

/** a binding coordinate that names no descriptor. */
#define	ACLCUR_BOX_BIND_NONE	0xFFFFFFFFu

/** WHAT KIND OF OBJECT a box describes.
 *
 * these were four ACLCUR_FLAG0_REG_* bits (`_GHOST`, `_PARAM`, `_VAR`, and the
 * `_DTOR` reservation) that all answered the same question — "what is this
 * register, as storage?" — from a per-register flag. an object has exactly ONE
 * kind, so a single field states it once and cannot hold two contradictory
 * answers.
 *
 * `_RESERVED` was a fifth, and it was dead: no site ever set or tested it. */
enum ACLCUR_BOX_KIND_ {
	/** not yet classified. */
	ACLCUR_BOX_KIND_NONE = 0,

	/** OWNS storage the function can name: an OpVariable, or an entry point's
	 * interface variable. this was ACLCUR_FLAG0_REG_VAR. */
	ACLCUR_BOX_KIND_VAR,

	/** the storage a POINTER VALUE names, which this function does not own:
	 * `*p` / `p->member` through a pointer it merely holds. the box belongs to
	 * the DEREF view over the pointer-holding register; it emits no storage
	 * of its own, and its `m_id_var` names what the pointer points at when
	 * that is a var the function can name. */
	ACLCUR_BOX_KIND_PTR,

	/** a function parameter: its id IS the value, it is an SSA value valid in
	 * every block, and it must never become an OpLoad operand. this was
	 * ACLCUR_FLAG0_REG_PARAM. */
	ACLCUR_BOX_KIND_PARAM
};

enum ACLCUR_FLAG0_BOX_ {
	/** this storage was requested to exist in memory: the address of the
	 * object is taken, so an OpVariable must be materialized even though no
	 * load or explicit store would otherwise require one.
	 *
	 * this was ACLCUR_FLAG0_REG_ALLOCATED. it is a property of the OBJECT,
	 * not of any one register that projects it — which is why it belongs
	 * here: every view of the box must see it, and no view had to propagate
	 * it. */
	ACLCUR_FLAG0_BOX_ALLOCATED = ACLCUR_FLAG0_MAX,

	/** the object's value lives in SSA and needs no memory.
	 *
	 * SET when the object is created for a Function-storage register; CLEAR
	 * for interface / global / workgroup / address-taken objects, whose
	 * value is observable outside the SSA scope and so must reach memory.
	 * inherited by construction by every register projecting the box. */
	ACLCUR_FLAG0_BOX_SCOPED,

	/** m_id_var has been computed for this object (it may be 0: "names no
	 * object"). stable, so the chain walk happens once. */
	ACLCUR_FLAG0_BOX_VAR_RESOLVED,

	/** m_id_ptee has been recorded: a pointer VALUE was stored into this
	 * object at least once. the field names the object it points at, or is 0
	 * when more than one (or one that cannot be named) was stored. */
	ACLCUR_FLAG0_BOX_PTR_VAR,

	/** the object holds its matrix in row-major order. clear means
	 * column-major, the default. a property of the DECLARATION, not of the
	 * type: an OpTypeMatrix carries no such operand. */
	ACLCUR_FLAG0_BOX_MATMGR_ROW,

	/** READING this object yields its OWN ADDRESS, not data stored in it: the
	 * entry point's interface variable, whose loaders copy the variable (or a
	 * view of it) rather than loading anything from behind it.
	 *
	 * this was ACLCUR_FLAG0_REG_ADDRESS. it is a property of the STORAGE —
	 * "this object IS a name for an address" — and it is always set together
	 * with aclcur_reg_box_addr_set() onto a variable the register did not mint,
	 * which is exactly the situation it describes.
	 *
	 * no write can invalidate such a value — the address of an object does not
	 * change when the object is written through it — so the store invalidation
	 * leaves it alone. that is what keeps a write through the argument from
	 * being re-derived on every statement. */
	ACLCUR_FLAG0_BOX_ADDR_VALUE,

	ACLCUR_FLAG0_BOX_MAX
};

aclcur_flag0_tent(ACLCUR_FLAG0_BOX_, aclcur_flag0_box);

typedef struct aclcur_box {
	struct {
		aclcur_reg_load_t*	m_load;
		aclcur_reg_store_t*	m_store;
		aclcur_reg_addr_t*	m_addr;
		aclcur_reg_size_t*	m_size;
		aclcur_reg_emit_t	*m_emit_reg, *m_emit_load, *m_emit_load_explicit
					, *m_emit_store, *m_emit_store_explicit;
	} m_in;

	/** the ROOT value tracker of this object (an ACLCUR_VTRACK). its subtree
	 * mirrors the object's sub-paths; see aclcur/vtrack.h. stamped at
	 * creation, so reading it is a field read. */
	aclcur_vtrackid_t	m_id_tracker;

	/** head of the singly-linked list of registers projecting this object. */
	aclcur_regid_t	m_reg_head;

	/** enum aclcur_box_kind: what this object IS as storage. */
	aclspv_wrd_t	m_kind;

	/** see enum SpvStorageClass_ */
	aclspv_wrd_t	m_storage_class;

	/** the DESCRIPTOR this object is bound to, or ACLCUR_BOX_BIND_NONE. a
	 * vectorisation alias names the SAME binding with a wider pointee, so the
	 * two descriptors address one storage — the identity has to be recorded
	 * here, because the entry-point emitter derives it from syntax the pass no
	 * longer has. */
	aclspv_wrd_t	m_bind_set;
	aclspv_wrd_t	m_bind_idx;

	/** the WORD INDEX of the OpEntryPoint operand count that the alias must
	 * bump when it appends itself to the interface, or ACLCUR_BOX_BIND_NONE.
	 * from spir-v 1.4 a global the entry point uses must be listed there, and a
	 * listed variable the interface omits is exactly what spirv-val rejects. */
	aclspv_wrd_t	m_idx_entp_cnt;

	/** the SPIR-V id of this object's ADDRESS: its OpVariable result id, the
	 * OpFunctionParameter it was bound to, or (for a PTR box) the held pointer
	 * value. 0 when it owns no address of its own. */
	aclcur_boxaddrid_t	m_id_addr;

	/** cached aclcur_reg_var() answer; valid only with
	 * ACLCUR_FLAG0_BOX_VAR_RESOLVED. 0 means "names no object". */
	aclspv_vid_t	m_id_var;

	/** the object the POINTER VALUE held here points at, valid only with
	 * ACLCUR_FLAG0_BOX_PTR_VAR. */
	aclspv_vid_t	m_id_ptee;

	/** this object's WRITE GENERATION: the count of stores that landed in it.
	 * a memoized value of any register viewing this object is current only
	 * while the generation it recorded still matches.
	 *
	 * it lives on the OBJECT, not on a register: a write lands in storage, and
	 * every register viewing that storage must see the bump — which is exactly
	 * what made this field's previous home (the var register) fragile, since it
	 * forced every viewer to resolve back to the one node that happened to
	 * carry it. */
	aclspv_wrd_t	m_gen;
} aclcur_box_t;

/** append a box node under the supplied band id: everything
 * aclcur_cfg_node_vtrack does (block stamping and skip bookkeeping, so every
 * block-tail computation still lands on the real terminator) and nothing else.
 * a box draws from the tracker band, never the emission counter, because it is
 * never emitted.
 *
 * returns the box's node id, or 0 on failure. */
aclcur_boxid_t	aclcur_cfg_node_box(aclcur_boxid_t c_id, h_aclspv_ctx_t h_ctx);

/** mint a box for storage object of the given class. c_allocated decides
 * whether it must be materialized. returns its PHYSICAL INDEX, or
 * ACLCUR_IDX_INVAL. */
aclcur_idx_t	aclcur_box_mint(
		aclspv_wrd_t		c_kind,
		aclspv_wrd_t		c_storage_class,
		aclspv_bool_t		c_scoped,
		h_aclspv_ctx_t		h_ctx
		);

/** does the object a register projects live in SSA (ACLCUR_FLAG0_BOX_SCOPED)?
 *
 * SCOPED is an OBJECT fact, and this is its only reader: the store policy asks
 * it instead of a per-register copy. a register projecting no box answers 0 —
 * the conservative reading, since an unowned value is observable elsewhere. */
ae2f_ccpure aclspv_bool_t	aclcur_reg_box_scoped(
		aclcur_regid_t			c_reg,
		const x_aclspv_ctx* ae2f_restrict	h_ctx);

/** the SPIR-V id of the OBJECT's address: its OpVariable result id, the
 * OpFunctionParameter it was bound to, or (for a PTR box) the held pointer
 * value. 0 when the object owns none.
 *
 * this is the ADDRESS OF THE STORAGE, which is a property of the object: an
 * entry point's argument register and the parameter bound to the same
 * OpFunctionParameter name ONE address, and so do every view of the object.
 * keeping it per register is what made aclcur_reg_of_addr() a full-buffer scan.
 *
 * a register projecting no box answers 0. */
ae2f_ccpure aclcur_boxaddrid_t	aclcur_reg_box_addr(
		aclcur_regid_t			c_reg,
		const x_aclspv_ctx* ae2f_restrict	h_ctx);

/** set the object's address. a register projecting no box is a no-op. */
void	aclcur_reg_box_addr_set(aclcur_regid_t c_reg, aclcur_boxaddrid_t c_addr, h_aclspv_ctx_t h_ctx);

/** set the object's address AND record that reading it yields that address
 * (ACLCUR_FLAG0_BOX_ADDR_VALUE). the two always travel together: an object
 * whose address is a variable the register did not mint is one whose read is
 * its address. spelling it once keeps the pair from drifting. */
void	aclcur_reg_box_addr_value_set(aclcur_regid_t c_reg, aclcur_boxaddrid_t c_addr, h_aclspv_ctx_t h_ctx);

/** does reading this object yield its own address? (see
 * ACLCUR_FLAG0_BOX_ADDR_VALUE) */
ae2f_ccpure aclspv_bool_t	aclcur_reg_box_addr_value(
		aclcur_regid_t			c_reg,
		const x_aclspv_ctx* ae2f_restrict	h_ctx);

/** the box whose address is c_addr, as a PHYSICAL INDEX, or
 * ACLCUR_IDX_INVAL. the address identifies the object, so this is exact. */
aclcur_idx_t	aclcur_box_of_addr(aclcur_boxaddrid_t c_addr, const x_aclspv_ctx* ae2f_restrict h_ctx);

/** a register projecting the box at c_idx, or 0. several may; this is a
 * convenient representative, preferring an owning one. */
aclcur_regid_t	aclcur_box_reg(aclcur_idx_t c_idx, h_aclspv_ctx_t h_ctx);

/** the cached aclcur_reg_var() answer for the object a register projects:
 * valid only with aclcur_reg_box_var_resolved(). 0 means "names no object". */
ae2f_ccpure aclspv_vid_t	aclcur_reg_box_var(
		aclcur_regid_t			c_reg,
		const x_aclspv_ctx* ae2f_restrict	h_ctx);

/** has the object's var answer been cached? */
ae2f_ccpure aclspv_bool_t	aclcur_reg_box_var_resolved(
		aclcur_regid_t			c_reg,
		const x_aclspv_ctx* ae2f_restrict	h_ctx);

/** cache the object's var answer. */
void	aclcur_reg_box_var_set(aclcur_regid_t c_reg, aclspv_vid_t c_var, h_aclspv_ctx_t h_ctx);

/** the object a register's pointer VALUE was stored to name, or 0. */
ae2f_ccpure aclspv_vid_t	aclcur_reg_box_ptee(
		aclcur_regid_t			c_reg,
		const x_aclspv_ctx* ae2f_restrict	h_ctx);

/** has a pointer value been recorded into the object? */
ae2f_ccpure aclspv_bool_t	aclcur_reg_box_ptee_recorded(
		aclcur_regid_t			c_reg,
		const x_aclspv_ctx* ae2f_restrict	h_ctx);

/** record (or retire) the object a stored pointer value names. */
void	aclcur_reg_box_ptee_set(aclcur_regid_t c_reg, aclspv_vid_t c_ptee, h_aclspv_ctx_t h_ctx);

/** the kind of the object a register projects, or ACLCUR_BOX_KIND_NONE when it
 * projects none. */
ae2f_ccpure aclspv_wrd_t	aclcur_reg_box_kind(
		aclcur_regid_t			c_reg,
		const x_aclspv_ctx* ae2f_restrict	h_ctx);

/** does the object a register projects carry flag bit c_flag
 * (an ACLCUR_FLAG0_BOX_ bit)? false when there is no box. */
ae2f_ccpure aclspv_bool_t	aclcur_reg_box_has(
		aclcur_regid_t			c_reg,
		aclspv_wrd_t			c_flag,
		const x_aclspv_ctx* ae2f_restrict	h_ctx);

/** set / clear flag bit c_flag on the object a register projects. a register
 * projecting no box is a no-op, which every caller here wants: the flags these
 * replace were only ever meaningful on an object. */
/** reclassify the object a register projects (enum aclcur_box_kind). one
 * assignment instead of a flag set plus a flag clear, so the object can never
 * be two kinds at once. */
void	aclcur_reg_box_reclass(aclcur_regid_t c_reg, aclspv_wrd_t c_kind, h_aclspv_ctx_t h_ctx);

void	aclcur_reg_box_set(aclcur_regid_t c_reg, aclspv_wrd_t c_flag, h_aclspv_ctx_t h_ctx);
void	aclcur_reg_box_clr(aclcur_regid_t c_reg, aclspv_wrd_t c_flag, h_aclspv_ctx_t h_ctx);

/** the box at physical index c_idx, or 0 when the index does not name one. */
ae2f_ccpure aclcur_box_t* aclcur_box_at(
		aclcur_idx_t			c_idx,
		const x_aclspv_ctx* ae2f_restrict	h_ctx
		);

/** the box a register projects, or 0 when it projects none (an alias: a
 * register whose storage belongs to another register's object). */
ae2f_ccpure aclcur_box_t* aclcur_reg_box(
		aclcur_regid_t			c_reg,
		const x_aclspv_ctx* ae2f_restrict	h_ctx
		);

/** the box NODE (not its payload) a register projects, 0 when it projects
 * none. the setters need the node, because the flags live on it. */
ae2f_ccpure aclcur_t* aclcur_reg_boxnode(
		aclcur_regid_t			c_reg,
		const x_aclspv_ctx* ae2f_restrict	h_ctx
		);

/** request that the object a register views EXIST IN MEMORY: its address is
 * taken, so an OpVariable must be materialized even when no load or explicit
 * store would ask for one.
 *
 * this is ACLCUR_FLAG0_BOX_ALLOCATED (formerly ACLCUR_FLAG0_REG_ALLOCATED). it
 * is set on the OBJECT, so one call serves every register viewing it and no
 * view has to propagate it. a register projecting no box keeps the request on
 * itself, so a caller never has to test first. */
void	aclcur_reg_box_alloc(aclcur_regid_t c_reg, h_aclspv_ctx_t h_ctx);

/** does the object a register views carry the allocation request? */
ae2f_ccpure aclspv_bool_t aclcur_reg_box_allocated(
		aclcur_regid_t			c_reg,
		const x_aclspv_ctx* ae2f_restrict	h_ctx
		);

/** record the object's major order in the box. */
void	aclcur_reg_box_scoped_clear(aclcur_regid_t c_reg, h_aclspv_ctx_t h_ctx);

#endif
