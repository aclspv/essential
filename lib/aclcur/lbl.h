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

#ifndef	aclcur_lbl_h
#define aclcur_lbl_h

#include <aclcur.h>
#include "./class.h"
#include <aclty/common.h>
#include "./flag0.h"
#include "./lbl/id.h"

enum ACLCUR_FLAG0_LBL_ {
	ACLCUR_FLAG0_LBL_ROOT	= ACLCUR_FLAG0_MAX,
	ACLCUR_FLAG0_LBL_LOOP,

	/** the label reads a register its own region does not define.
	 * see aclcur_lbl_is_const() / aclcur_lbl_cfg_pure(). */
	ACLCUR_FLAG0_LBL_NOCONSTANT,

	/** the label writes a register its own region does not define.
	 * see aclcur_lbl_is_pure() / aclcur_lbl_cfg_pure(). */
	ACLCUR_FLAG0_LBL_NOPURE,

	ACLCUR_FLAG0_LBL_MAX

};

aclcur_flag0_tent(ACLCUR_FLAG0_LBL_, aclcur_flag0_lbl);

typedef struct aclcur_lbl {
	/** PHYSICAL number of operations, INCLUDING SELF. */
	aclspv_wrd_t		m_nop;

	/** root of it. */
	aclcur_lblid_t		m_root;

	/** cursor-buffer index of the currently open label.
	 * only the root label's value is authoritative; see
	 * aclcur_get_idx_lbl_cur(). ACLCUR_IDX_INVAL when none. */
	aclcur_idx_t		m_idx_cur;

	/** function-level: the last traversed top-level path ended in a
	 * return. only the root label's value is authoritative. */
	aclspv_bool_t		m_fnret;

	/** function-level: the current function reads a register it does not
	 * own (a non-Function storage register). only the root label's value
	 * is authoritative, like m_fnret. see aclcur_fn_is_const(). */
	aclspv_bool_t		m_fn_noconstant;

	/** function-level: the current function writes a register it does not
	 * own. only the root label's value is authoritative. see
	 * aclcur_fn_is_pure(). */
	aclspv_bool_t		m_fn_nopure;

	/** current lexical loop targets. only the root label's values are
	 * authoritative; a while saves/sets/restores them around its body. */
	aclcur_lblid_t		m_break_loop;
	aclcur_lblid_t		m_continue_loop;

	/** index into m_ssa_pred_cache.m_slot, or ACLCUR_IDX_INVAL when this
	 * label's predecessor list has not been cached yet. */
	aclspv_wrd_t		m_pred_slot;

	/** proven emit-live (reachable from the root). monotonic: edges are
	 * only added, so once set it never goes back. */
	aclspv_bool_t		m_live;

	/** THE BLOCK THAT BRANCHES HERE — the "lexical parent" — and this
	 * block's depth along that chain. both are cached because finding the
	 * parent is a SCAN of the cursor buffer (a label's own m_lbl is its own
	 * id, not its parent), and the depth sums one scan per level. querying
	 * that per op made a long straight-line body quadratic: a 5000-statement
	 * function spent 90% of its build time in this scan.
	 *
	 * stamped once, by aclcur_cfg_lbl, when the naming branch is already in
	 * the buffer. 0 means "not computed yet", which the accessor treats as
	 * "root or unreferenced". */
	aclcur_lblid_t		m_parent;
	aclspv_wrd_t		m_depth;

	/** m_parent / m_depth have been stamped. */
	aclspv_bool_t		m_parent_ready;
} aclcur_lbl_t;

/** 
 * get current branch label.
 * has a possibility to fail.
 * */
ae2f_ccpure aclcur_lblid_t aclcur_get_lbl_last(h_aclspv_ctx_t h_ctx);
ae2f_ccpure aclcur_t* aclcur_get_lbl_last1(h_aclspv_ctx_t h_ctx);

/** cursor-buffer index of the currently open label (the one the next node
 * belongs to). O(1): read from the root label. ACLCUR_IDX_INVAL before the
 * root is bootstrapped. */
ae2f_ccpure aclcur_idx_t aclcur_get_idx_lbl_cur(const x_aclspv_ctx* ae2f_restrict h_ctx);

/** the currently open label, or 0 before the root is bootstrapped. */
ae2f_ccpure aclcur_t* aclcur_get_lbl_cur1(h_aclspv_ctx_t h_ctx);

/** id of the currently open label, or 0. */
ae2f_ccpure aclcur_lblid_t aclcur_get_lbl_cur(h_aclspv_ctx_t h_ctx);

/** is the currently open block still missing its terminator? */
aclspv_bool_t aclcur_lbl_cur_is_open(h_aclspv_ctx_t h_ctx);

/** function-level "last top-level path returned" bit. */
ae2f_ccpure aclspv_bool_t aclcur_get_fnret(const x_aclspv_ctx* ae2f_restrict h_ctx);
void aclcur_set_fnret(aclspv_bool_t c_ret, h_aclspv_ctx_t h_ctx);

/** current lexical loop targets, 0 when not in a loop. */
ae2f_ccpure aclcur_lblid_t aclcur_get_break_loop(const x_aclspv_ctx* ae2f_restrict h_ctx);
ae2f_ccpure aclcur_lblid_t aclcur_get_continue_loop(const x_aclspv_ctx* ae2f_restrict h_ctx);
void aclcur_set_break_loop(aclcur_lblid_t c_lbl, h_aclspv_ctx_t h_ctx);
void aclcur_set_continue_loop(aclcur_lblid_t c_lbl, h_aclspv_ctx_t h_ctx);

/** root is not bootstrapped by this. */
aclcur_lblid_t aclcur_cfg_lbl(aclcur_lblid_t c, h_aclspv_ctx_t h_ctx);

/** 
 * returns 0 on failure
 *
 * mark a label as the loop header (the while-cond block).
 * only the header takes the marker: the back edge is not carved yet
 * when its loads resolve, so no graph shape reveals the loopness then.
 * everything else (the body, the store-side and phi-side decisions)
 * is derived from graph structure: the loop JC's continue target at
 * carve time, and emit-time cycle membership.
 *
 * */
aclcur_lblid_t aclcur_cfg_lbl_loop(aclcur_lblid_t c, h_aclspv_ctx_t h_ctx);

/** does the body being carved have no fall-through?
 *
 * the answer lives on the root label's ACLCUR_FLAG0_LBLTERM bit and covers
 * everything carved into that body — an inlined slice sets it while it is
 * carved, and the next label opened in the enclosing body clears it. a
 * selection arm holding a return adds no merge edge when it is set. */
aclspv_bool_t aclcur_lbl_is_fnterm(h_aclspv_ctx_t h_ctx);

/** set / clear the no-fall-through answer above. */
void aclcur_set_lbl_fnterm(aclspv_bool_t c_on, h_aclspv_ctx_t h_ctx);

/**
 * return type of the current function: the root label's `m_ty`.
 *
 * the root label is node 0 of the cursor buffer (see aclcur_cfg_root);
 * this is the single source of truth for the return type. returns
 * ACLSPV_ID_VOID when the buffer has no root yet.
 * */
ae2f_ccpure aclty_id_t aclcur_get_retty(const x_aclspv_ctx* ae2f_restrict h_ctx);

/** 
 * bootstrap the root label as the first node of the cursor buffer.
 *
 * unlike aclcur_cfg_lbl, this does not require a previous label:
 * it appends node 0 by hand (no get_lbl_last1 needed).
 *
 * c_retty becomes the node's m_ty (the function return type, see
 * struct aclcur::m_ty).
 *
 * the buffer must be empty when called.
 * */
aclcur_lblid_t aclcur_cfg_root(aclty_id_t c_retty, h_aclspv_ctx_t h_ctx);

aclspv_compile_t EMIT_aclcur_lbl(h_aclcur_t h, h_aclspv_ctx_t h_ctx);

#include "./lbl/dfs.h"
#include "./lbl/reach.h"
#include "./lbl/pure.h"

#endif
