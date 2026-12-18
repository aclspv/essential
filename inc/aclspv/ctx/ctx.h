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

/** this is not necessarily public. */

#ifndef	aclspv_ctx_ctx_h
#define aclspv_ctx_ctx_h

#include <aclspv/wrd.h>
#include <aclspv/id.h>
#include <aclspv/usrcfg.h>
#include <aclspv/enum/err.h>
#include <aclspv/enum/id.h>
#include <aclspv/vec.h>
#include <clang-c/Index.h>
#include <aclspv/diag/ctx.h>

/** fixed number of distinct built-ins one module may declare. */
#define	ACLSPV_OCL_BUILTIN_MAX	16

typedef struct aclval	aclval_t;
typedef struct aclty	aclty_t;
typedef struct aclcur	aclcur_t;
typedef aclspv_wrd2_t	aclcur_lbl_dfs_visit_t;
typedef struct aclspv_entp	aclspv_entp_t;
typedef struct aclspv_fn	aclspv_fn_t;

struct a_aclspv_ctx {
	/** sub-ctx for something not should be emitted */
	h_aclspv_ctx_t		m_ctx_slave;
	h_aclspv_diag_t		m_diag;

	/** optional: set by aclspv_ctx_change_diag(); called before m_err is
	 * raised so the abort record can still be appended. */
	void			(*m_diag_push)(h_aclspv_ctx_t, aclspv_compile_t);
	aclspv_bool_t		m_in_diag_push;

	/** optional message for the next automatic ABORT record. the hook
	 * copies it and clears it. */
	const char*		m_diag_msg;
	aclspv_wrd_t		m_diag_msg_num;

	/** cache for elements related to unsigned integer constants [lib_build_constant] */
	x_aclspv_vec		m_constant_cache;

	/** 
	 * @brief
	 * cache for cursors for parsing one function 
	 * for its use see util/cursor.h
	 *
	 * [aclcur_t]
	 *
	 * @details
	 * reset on every function
	 * */
	x_aclspv_vec		m_cursors;

	/** the write buffer of a pass that adds or removes nodes (see
	 * lib/aclcur/ra/swap.c). a rewriting pass fills this and the pipeline
	 * shallow-swaps it with m_cursors, so the graph a pass reads is never a
	 * half-written one and a failed pass rolls back by not swapping. unused
	 * (and empty) when no rewriting pass has run. */
	x_aclspv_vec		m_cursors_out;

	/** id -> cursor-buffer index for O(1) node lookup (aclcur_get_node /
	 * aclcur_idx_of). open addressing over a power-of-two slot array; key 0
	 * is the empty sentinel (id 0 is never a valid lookup key). reset with
	 * m_num_cursor. */
	struct {
		x_aclspv_vec	m_slot;
		aclspv_wrd_t	m_cap;
		aclspv_wrd_t	m_num;
	}			m_cur_idmap;

	/** cursor indices of CFG branch nodes (ACLCUR_J / ACLCUR_JC /
	 * ACLCUR_SW), in cursor order. the SSA predecessor walk enumerates
	 * these instead of scanning every cursor. reset with m_num_cursor. */
	struct {
		x_aclspv_vec	m_idx;
		aclspv_wrd_t	m_num;
	}			m_ssa_branch;

	/** the register-allocation analysis bundle of the current function
	 * (see lib/aclcur/ra). built by aclcur_ra_run for every function;
	 * freed by aclcur_ra_free at the next function's bootstrap. an empty
	 * (zeroed) vec before the bundle exists — the bundle lives in this
	 * vec's buffer as a single struct aclcur_ra. */
	x_aclspv_vec		m_ra;

	/** per-node scratch operand list for the liveness use scan
	 * (lib/aclcur/ra/live.c), sized to the largest operand count in the
	 * graph. freed with the RA bundle by aclcur_ra_free. */
	x_aclspv_vec		m_ra_opnd;

	/** per-label predecessor cache (see aclcur/load.c). one fixed-width slot
	 * per label that has been queried; each label node holds its slot index
	 * in m_d.m_lbl.m_pred_slot. the predecessor array lives in m_ssa_pred_blk,
	 * allocated on demand as the high-water mark grows, so the per-block
	 * capacity is a runtime value (m_ssa_pred_cap) and not a compile-time
	 * bound. reset with m_num_cursor. */
	struct {
		x_aclspv_vec	m_slot;
		aclspv_wrd_t	m_num;
	}			m_ssa_pred_cache;

	/** predecessor storage of m_ssa_pred_cache: m_ssa_pred_cap entries per
	 * slot, slot s occupying [s * m_ssa_pred_cap, (s + 1) * m_ssa_pred_cap).
	 * grown to the current high-water mark only; never shrunk. reset with
	 * m_num_cursor. */
	x_aclspv_vec		m_ssa_pred_blk;

	/** entries reserved per slot in m_ssa_pred_blk (0 before the first
	 * fill). the per-block predecessor capacity is this value, doubled
	 * whenever a block overflows it. */
	aclspv_wrd_t		m_ssa_pred_cap;

	/** visited-block chain of the SSA emit-liveness walk (s_ssa_lbl_live):
	 * growable scratch shared by every query, so a block with many
	 * predecessors is not bounded by a fixed walk depth. reset per
	 * function with m_num_cursor. */
	x_aclspv_vec		m_ssa_live;

	/** depth of m_ssa_live (number of blocks on the active liveness walk). */
	aclspv_wrd_t		m_ssa_live_num;

	/** private copies of one block's predecessor list, stacked per frame,
	 * for the resolutions that recurse while iterating it (a refill may
	 * rebuild, and move, the slot being read). growable; reset with
	 * m_num_cursor. */
	x_aclspv_vec		m_ssa_preds;

	/** ids per reservation in m_ssa_preds; widened when a list outgrows it. */
	aclspv_wrd_t		m_ssa_preds_cap;

	/** next free reservation. rolled back to 0 at every resolution root: a
	 * root query is the only thing that can still be walking a list. */
	aclspv_wrd_t		m_ssa_preds_num;

	/** (value, label) operands of the phi chain the SSA resolution is about
	 * to create (struct s_ssa_kv, aclcur/load.c). growable, because a block
	 * hands over one operand per predecessor and that count is whatever the
	 * carved graph says. reset with m_num_cursor. */
	x_aclspv_vec		m_ssa_mslot;

	/** entries per resolution frame in m_ssa_mslot: the block a nested
	 * resolution writes its operands into, so a caller's list survives the
	 * recursion. doubled when a frame overflows it. reset with m_num_cursor. */
	aclspv_wrd_t		m_ssa_mslot_cap;

	/** covered-label scratch of the post-carve carry fill (s_ssa_fill_pass):
	 * the labels one authoritative chain already carries. growable and only
	 * live for the duration of one chain, since a chain has no compile-time
	 * length. reset with m_num_cursor. */
	x_aclspv_vec		m_ssa_cov;

	/** (reg, lbl) -> value-flow phi chain head (see aclcur/load.c). one
	 * record per chain, so the phi-reuse scan is O(#chains) not O(cursors).
	 * reset with m_num_cursor. */
	struct {
		x_aclspv_vec	m_slot;
		aclspv_wrd_t	m_num;
	}			m_ssa_phi;

	/** memoised (reg, lbl) -> entry value of the SSA resolver. a positive
	 * result is kept across queries; ACLCUR_SSA_NONE is kept only for the
	 * current query (m_ssa_qgen), because a later store or branch can turn
	 * it into a value. reset with m_num_cursor. */
	struct {
		x_aclspv_vec	m_slot;
		aclspv_wrd_t	m_cap;
		aclspv_wrd_t	m_num;
	}			m_ssa_entry;

	/** generation of the current SSA entry-resolution query. 0 marks a
	 * positive (cross-query) memo; NONE memos carry the generation they
	 * were taken in and are rejected once it moves on. */
	aclspv_wrd_t		m_ssa_qgen;

	/** visited-block chain of the SSA entry resolver (s_ssa_entry_r): a
	 * growable scratch shared by every query, so a deep straight-line
	 * merge run no longer needs a fixed stack bound. reset per function
	 * with m_num_cursor. */
	x_aclspv_vec		m_ssa_visit;

	/** depth of m_ssa_visit (number of blocks on the active resolution
	 * chain). reset to 0 at each resolution root. */
	aclspv_wrd_t		m_ssa_visit_num;

	/** the dominance analysis of the current function (see
	 * lib/aclcur/lbl/dom.h). built on demand by aclcur_dom_build; empty
	 * (zeroed) until something asks, so a compile that never queries
	 * dominance pays nothing. invalidated by aclcur_dom_free when the cursor
	 * buffer is reset for the next function. */
	struct {
		/** per block, index-addressed: aclcur_dom_blk_t[] */
		x_aclspv_vec	m_blk;
		aclspv_wrd_t	m_num_blk;

		/** block index -> CURSOR index (its position in m_cursors, so a
		 * successor lookup never scans), and the open-addressed reverse map
		 * id -> block index (keys, then values). */
		x_aclspv_vec	m_cur;
		x_aclspv_vec	m_idx;
		aclspv_wrd_t	m_idx_cap;

		/** analysis scratch, all sized m_num_blk: the reverse-post-order
		 * numbering, the DFS stack (and its colour), and the index-form
		 * idoms the intersection works in. one allocation, so no array can
		 * outgrow another. */
		x_aclspv_vec	m_work;

		/** the predecessor table, built once, in CSR form: m_pred_pnum[b]
		 * slots for block b, at m_pred_off[b]. sized from the actual edge
		 * count of the graph, and one count + one offset word per block.
		 * lets the fixpoints walk "who branches here" instead of testing an
		 * edge per block. */
		x_aclspv_vec	m_pred;
		x_aclspv_vec	m_pred_pnum;
		x_aclspv_vec	m_pred_off;

		/** the cursor count this describes; a query compares it. only
		 * meaningful when m_built is set, since 0 is a valid count (a
		 * fresh context, and the instant before aclcur_cfg_root). */
		aclspv_wrd_t	m_from_cursor;

		/** the build FINISHED for m_from_cursor — including the case where
		 * it found no block at all. without this, "built against an empty
		 * buffer" and "never built" are the same state (m_from_cursor == 0),
		 * and an empty function would be re-scanned on every call. */
		aclspv_bool_t	m_built;

		/** the build did not finish: queries stay conservative and the next
		 * read retries. */
		aclspv_bool_t	m_bad;

		/** how many times the analysis pass has RUN (not merely been asked
		 * for one), so a caller or a test can tell "the pipeline took the
		 * fast path" from "every query fell back to its walk". */
		aclspv_wrd_t	m_num_run;
	} m_dom;

	/** the termination / reachability analysis of the current function (see
	 * lib/aclcur/ra/term.h). always built: the function emitter's fall-off
	 * terminator is decided from it, so no flag gates it. freed by
	 * aclcur_term_free when the cursor buffer is reset for the next function. */
	struct {
		/** per block, index-addressed: the block's flags (enum
		 * aclcur_term_blk_) */
		x_aclspv_vec	m_blk;
		aclspv_wrd_t	m_num_blk;

		/** block index -> CURSOR index of its label node (a label always
		 * leads its block: p_lbl[m_nop] covers the block's region). */
		x_aclspv_vec	m_idx;

		/** the reachability walk's worklist, one slot per block. */
		x_aclspv_vec	m_work;

		/** the cursor count this describes / the build finished (as m_dom) */
		aclspv_wrd_t	m_from_cursor;
		aclspv_bool_t	m_built;
		aclspv_bool_t	m_bad;

		/** the last block the emitter writes ends with a terminator: the
		 * function needs NO fall-off return (1), or it does (0). */
		aclspv_bool_t	m_tail_terminated;

		/** blocks holding code after a terminator statement (unreachable,
		 * non-empty, physically right after a terminated block). */
		aclspv_wrd_t	m_num_after_term;

		/** the first such block's label-id order in the buffer, so a
		 * diagnostic can point at it (-1 when none). */
		aclspv_wrd_t	m_first_after_term_idx;

		/** how many times the pass has RUN, like m_dom.m_num_run. */
		aclspv_wrd_t	m_num_run;
	} m_term;

	/** the loop-vectorisation stage's TOTALS across the whole compile
	 * (lib/aclcur/ra/loopvec.c). the candidate table itself is per function and
	 * dies with the function's RA bundle; these counters outlive it, so a
	 * caller or a test can tell what the stage did without the bundle. */
	struct {
		/** loops the analysis judged, and how many of those it accepted. */
		aclspv_wrd_t	m_num_loop;
		aclspv_wrd_t	m_num_cand;

		/** loops each transformation pass actually rewrote. */
		aclspv_wrd_t	m_num_split;
		aclspv_wrd_t	m_num_guard;
		aclspv_wrd_t	m_num_epilogue;
	} m_vec;

	/** per-block instruction-dedup scratch (aclcur_opdedup_*): the signature
	 * of every op minted in the CURRENT open block, so an equal op is reused
	 * instead of rescanned over the cursor buffer. cleared on every label
	 * open, so it is tiny; the underlying buffer keeps its high-water mark. */
	x_aclspv_vec		m_opdedup;
	aclspv_wrd_t		m_opdedup_num;

	/** the op-dedup HASH INDEX: m_opdedup.m_p holds one bucket head (an
	 * m_opdedup index, or ACLCUR_OPDEDUP_NIL) per signature, and
	 * m_opdedup_bkt_cap is that bucket count (a power of two, 0 before the
	 * first add). it exists so aclcur_opdedup_find walks one signature's
	 * records instead of every record — see aclcur_opdedup_t::m_bkt_next. */
	x_aclspv_vec		m_opdedup_bkt;
	aclspv_wrd_t		m_opdedup_bkt_cap;

	x_aclspv_vec		m_cur_lbl_dfs;
	x_aclspv_vec		m_cur_lbl_dfs_visit;

	/** 
	 * @brief
	 * cache for complex types which needs to be stored somewhere
	 * for its use see util/cxtp.h
	 *
	 * [aclty_t]
	 * */
	x_aclspv_vec		m_type_uniques;

	struct {
		/** 
		 * [*]		general-purpose true temporary vector
		 * */
		x_aclspv_vec	m_v0;
	}	m_tmp;

	/**
	 * @brief	expression evaluation scratch.
	 *
	 * an expression evaluator owns one boot scale (see aclutil/scale.h) and one
	 * command-counter stack. a statement expression evaluates statements
	 * while an expression is still being evaluated, so the two evaluators
	 * must not share this scratch: the outer pair is parked on the `_stck`
	 * vectors and the inner evaluator gets a fresh pair of its own. each
	 * stack carries its own count so it can be disposed in LIFO order.
	 * */
	struct {
		/** [emit::body] boot scale */
		x_aclspv_vec	m_bootscale;

		/** [emit::body] command counter stack */
		x_aclspv_vec	m_cmdcountstck;

		/** parked boot scales of the suspended (outer) evaluators */
		x_aclspv_vec	m_bootscale_stck;
		aclspv_wrd_t		m_num_bootscale_stck;

		/** parked command-counter stacks of the suspended evaluators */
		x_aclspv_vec	m_cmdcountstck_stck;
		aclspv_wrd_t		m_num_cmdcountstck_stck;
	}	m_body;

	/** the execution model of the function whose body is being carved,
	 * read from its `aclspv_execmodel` annotation; `SpvExecutionModelMax`
	 * for a plain function (a helper with no model of its own — the caller's
	 * stage is the one the validator checks). set by
	 * aclemit_fndecl_bodycfg, read by the body emitter's stage rules (e.g.
	 * `aclspv_emit_mesh_tasks` is TaskEXT-only). */
	aclspv_wrd_t		m_exec_model;

	aclspv_compile_t	m_err;

	/** the Vulkan shader-untyped-pointers requirement has been checked. */
	aclspv_wrd_t		m_vk_untyped_ready;

	/** the Vulkan descriptor-heap dependency set has been checked and is
	 * ready for this module. keeps m_vk_ext_req_tryadd from being called twice. */
	aclspv_wrd_t		m_vk_desc_heap_ready;

	/** 
	 * @brief
	 * number of `m_cursors`.	\n
	 * for its use see util/cursor.h
	 *
	 * @details
	 * reset on every function
	 * */
	aclspv_wrdcount_t	m_num_cursor;

	/** @see `m_type_uniques` */
	aclspv_wrdcount_t	m_num_type_uniques;
	aclspv_wrdcount_t	m_num_constant_cache;

	/**
	 * @var		m_id
	 * @brief	id
	 * */
	aclspv_id_t		m_id;

	/** the id band of the VALUE TRACKERS (ACLCUR_VTRACK).
	 *
	 * a tracker is memoization state: it is never emitted, so it must not
	 * draw from m_id — doing so would shift every SPIR-V id that follows and
	 * change the module byte-for-byte for no reason. it gets its own counter
	 * in a band no emitted id can reach, so the two never collide and
	 * m_id is untouched by tracker creation. reset with m_id. */
	aclspv_id_t		m_id_track;

	/** write generations. a register's cached value carries the generations it
	 * was filled at and is current only while they match — so a store
	 * invalidates every other cached value of the same var with two word
	 * increments instead of a walk over the cursor buffer.
	 *
	 * m_gen_alias   : every store whose VAR cannot be named (a pointer
	 *                 parameter, a pointer read back from memory) — such a
	 *                 write may land in ANY var, so it invalidates the caches
	 *                 of named vars too.
	 * see aclcur_reg_val_current. */
	aclspv_wrd_t		m_gen_alias;

	struct {
		aclspv_wrdcount_t
			m_capability,
			m_extinst,
			m_ext,
			m_memmodel,
			m_entp,
			m_execmode,
			m_name,
			m_name_symbol,
			m_decorate,
			m_types,
			m_vars,
			m_fndef,
			m_fnimpl;
	}
	/** 
	 * @brief	DO NOT EDIT THIS OUTSIDE THIS LIBRARY IF YOU DO NOT HAVE ENOUGH CONTEXT 
	 * */
	m_count;

	struct {
		aclspv_wrdcount_t
			m_num_fn,
			m_num_fn_static,
			m_num_entp;

		/**
		 * @var		m_fn
		 * @brief	normal functions (external linkage)
		 * @see		lib_build_fn_t
		 * */
		x_aclspv_vec	m_fn;

		/**
		 * @var		m_fn_static
		 * @brief	internal-linkage functions (`static`). keyed by USR, not by
		 *		name: two static entities may share one display name.
		 * @see		aclsym_fn_t
		 * */
		x_aclspv_vec	m_fn_static;

		/**
		 * @var		m_entp
		 * @brief	entry functions
		 * @see		lib_build_entp_t
		 * */
		x_aclspv_vec	m_entp;

		/**
		 * @var		m_fn_name
		 * @brief	flat byte storage for the names of `m_fn`: each symbol
		 *		owns [m_idx_name, m_idx_name + m_len_name).
		 *		no cursor is kept: names are the durable identity and a
		 *		4-byte mark points back into a live translation unit.
		 * @see		aclsym_fn_t
		 * */
		x_aclspv_vec	m_fn_name;

		/** number of bytes in `m_fn_name`. */
		aclspv_wrdcount_t	m_num_fn_name;

		/**
		 * @var		m_fn_static_name
		 * @brief	flat byte storage for the names and USRs of `m_fn_static`.
		 *		separate from m_fn_name so the static cache can shrink back to
		 *		zero without touching the normal names.
		 * @see		aclsym_fn_t
		 * */
		x_aclspv_vec	m_fn_static_name;

		/** number of bytes in `m_fn_static_name`. */
		aclspv_wrdcount_t	m_num_fn_static_name;
	}			m_fnlist;

	/** untyped pointer value -> its use-site data type. `OpTypeUntypedPointerKHR`
	 * itself carries no data type; this side table supplies the type for
	 * `OpUntypedAccessChainKHR`, `OpUntypedImageTexelPointerEXT` and atomics. */
	x_aclspv_vec		m_untyped_dt;
	aclspv_wrdcount_t	m_num_untyped_dt;

	/**
	 * @var		m_section
	 * @brief	each section for m_ret
	 * */
	struct {
		x_aclspv_vec
			m_capability,
			m_extinst,
			m_ext,
			m_memmodel,
			m_entp,
			m_execmode,
			m_name,
			m_name_symbol,
			m_decorate,
			m_types,
			m_vars,
			m_fndef,
			m_fnimpl;
	}			m_section;

	aclspv_id_t		m_id_defaults[ACLSPV_ID_END];

	/** OpenCL built-in Input variables, keyed by SpvBuiltIn_. a Kernel
	 * argument declared with aclspv_storage_class(1) + aclspv_bltin(N) is a
	 * module-scope variable, not an OpFunctionParameter. */
	struct {
		aclspv_wrd_t	m_num;
		struct {
			aclspv_wrd_t	m_builtin;
			aclspv_id_t	m_var;
		} m_ent[ACLSPV_OCL_BUILTIN_MAX];
	} m_ocl_builtin;

	/** push constant should be singleton. */
	aclspv_wrd_t		m_push_size_ty_pad;
	aclspv_wrd_t		m_num_push_constant_func;

	CXCursorVisitor		m_work_nxt;
	CXClientData		m_work_data;

	/** the translation-unit root of the last compile pass, or a null cursor
	 * when no pass has run.
	 *
	 * aclspv_ctx_build4 reads it only to tell "a source has vouched for this
	 * module" from "nothing has been compiled yet": the build it performs
	 * decorates exports and declares imports from the symbol cache, never by
	 * walking this translation unit. so the unit may already be disposed —
	 * but nothing here frees it, and nothing here may walk it. */
	CXCursor		m_root_built;

	/** the implicit `this` pointer register of the method currently being
	 * emitted; 0 in a free function. member reads/writes and method calls
	 * use it when libclang hides the implicit base. */
	aclspv_id_t		m_this;

	/** destructor-scope stack (see aclutil/scale.h). each frame owns its
	 * local objects in declaration order. */
	x_aclspv_vec		m_dtor_scope;

	/** state of the function body currently being inlined. */
	struct {
		aclspv_bool_t	m_active;
		aclspv_id_t	m_lbl_end;
		aclspv_id_t	m_reg_ret;
		aclspv_id_t	m_ty_ret;
		aclspv_wrd_t	m_dtor_base;
		aclspv_bool_t	m_branched;
		aclspv_wrd_t	m_depth;
		aclspv_id_t	m_reg_returned;
		aclspv_id_t	m_merge[16];
		aclspv_wrd_t	m_merge_depth;
		aclspv_bool_t	m_terminated;
	} m_inline;

	/**
	 * @brief	GNU statement expression (`({ ... })`) emitter.
	 *
	 * set by aclemit while a function body is being emitted: it carves the
	 * statement list of c_stmtexpr into the current control-flow context.
	 * it returns the value id of the block's last expression (0 on failure)
	 * and stores that value's type id through rw_ty.
	 *
	 * null outside body emission, where a statement expression would mean
	 * the expression is being evaluated as a constant and cannot be carved.
	 * */
	aclspv_id_t		(*m_stmtexpr)(CXCursor c_stmtexpr, aclspv_id_t* rw_ty, struct a_aclspv_ctx* h_ctx);
	aclspv_wrd_t		m_ctx_sz;
	void*			m_ctx_base;
	aclspv_usrcfg_t		m_usrcfg;
};

#endif
