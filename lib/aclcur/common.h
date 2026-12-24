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

#ifndef	aclcur_common_h
#define aclcur_common_h

#include <acldef.h>
#include <aclty/common.h>

#include "../aclcur.h"
#include "./lbl.h"
#include "./j.h"
#include "./jc.h"
#include "./sw.h"
#include "./reg.h"
#include "./box.h"
#include "./class.h"
#include "./load.h"
#include "./phi.h"
#include "./store.h"
#include "./op.h"
#include "./opX.h"
#include "./emit.h"
#include "./vtrack.h"
#include "./term.h"

struct aclcur {
	union {
		aclcur_lbl_t	m_lbl;
		aclcur_j_t	m_j;
		aclcur_jc_t	m_jc;
		aclcur_sw_t	m_sw;
		aclcur_sw_case_t m_sw_case;
		aclcur_reg_t	m_reg;
		aclcur_box_t	m_box;
		aclcur_load_t	m_load;
		aclcur_store_t	m_store;
		aclcur_phi_t	m_phi;
		aclcur_op_t	m_op;
		aclcur_opx_t	m_opx;
		aclcur_opx_mbr_t	m_opx_mbr;
		aclcur_vtrack_t		m_vtrack;
	}		m_d;

	CXCursor	m_cur;

	/** enum ACLCUR_FLAG0_ */
	aclspv_wrd_t	m_flag0;

	/** the node's id: a compile-time handle, NOT the node's index in the
	 * buffer (the layout is append-only, so the index could serve as one —
	 * see struct aclcur). it doubles as the register's SPIR-V result id for a
	 * register that owns storage (aclcur_regvar_emit_reg emits
	 * `OpVariable <ty> <m_id>`), which is why the entry-point argument path
	 * and the function-parameter path patch it to the id they emitted. */
	aclcur_id_t	m_id;

	/** current label */
	aclcur_lblid_t	m_lbl;

	/** enum ACLCUR_ */
	aclspv_wrd_t	m_class;
	aclspv_vid_t	m_val;	

	/** 
	 * type of m_val.
	 *
	 * special: for 0th element(root label), this is a return type of the function.
	 * */
	aclty_id_t	m_ty;

	/** number of cursor referenced. */
	aclspv_wrd_t	m_num_ref;

	/** number of word count to be skipped to get next cursor. */
	aclspv_wrd_t	m_num_skip;
	/** number of word count to be skipped to get previous cursor */
	aclspv_wrd_t	m_num_skip_prv;

	/** depth of this cursor */
	aclspv_wrd_t	m_depth;

	/** NO CACHE FIELDS HERE. a node's cached value and its literal fold live on a
	 * VTRACK node (see aclcur/vtrack.h), reached through
	 * aclcur_reg_memo_*; a node's write generation lives on its BOX (see
	 * aclcur/box.h). the node itself holds identity and graph links only. */
};

/** the literal fold a value is known to stand for. a value is one when
 * .m_mask has ACLTRL_MASK_LTRL; see enum ACLUTIL_LITERAL_. */
typedef struct aclcur_lit {
	acltrl_t	m_lit;
	aclspv_wrd_t	m_mask;
} aclcur_lit_t;

aclcur_id_t aclcur_cfg_node2(aclspv_id_reserved_t c_newid, h_aclspv_ctx_t h_ctx, aclspv_bool_t c_toskip);

/** append a value-tracker node under the supplied band id: everything
 * aclcur_cfg_node2 does — depth, skip bookkeeping, label stamping (the
 * tracker is a block member, counted in m_nop) — minus the RESERVED-tail
 * claim and minus the newid draw. the claim is the whole point of the
 * sibling: a claim would hand back a pending real node's slot and id,
 * ignoring the band, and every emitted id after it would shift. see the
 * definition for the full account. */
aclcur_idn_t aclcur_cfg_node_vtrack(aclcur_idn_t c_id, h_aclspv_ctx_t h_ctx);

/** 
 * this assigns new id
 * assumes skipping is not happening
 *
 * see aclcur_cfg_node2
 * */
static ae2f_inline_f aclcur_id_t aclcur_cfg_node(aclspv_id_reserved_t c, h_aclspv_ctx_t h_ctx) {
	return aclcur_cfg_node2(c, h_ctx, 0);
}

/** record a CFG branch node (ACLCUR_J / ACLCUR_JC / ACLCUR_SW) index so the
 * SSA predecessor walk can enumerate branches without scanning every cursor.
 * returns 0 on success. */
aclspv_bool_t aclcur_cfg_branch_note(aclcur_idx_t c_idx, h_aclspv_ctx_t h_ctx);

ae2f_ccpure aclcur_t*	aclcur_get_node(aclcur_id_t c, const x_aclspv_ctx* ae2f_restrict h_ctx);
ae2f_ccpure aclcur_t* aclcur_get_node_prv(aclcur_id_t c, const x_aclspv_ctx* ae2f_restrict h_ctx);
ae2f_ccpure aclcur_t* aclcur_get_node_nxt(aclcur_id_t c, const x_aclspv_ctx* ae2f_restrict h_ctx);

/** O(1) node access through its cursor-buffer index.
 * returns 0 when the index is out of range or ACLCUR_IDX_INVAL. */
ae2f_ccpure aclcur_t* aclcur_get_node_idx(
		aclcur_idx_t			c_idx,
		const x_aclspv_ctx* ae2f_restrict h_ctx
		);

/** O(n) reverse lookup: index of the node carrying `c_id`.
 * returns ACLCUR_IDX_INVAL when no node has it. */
ae2f_ccpure aclcur_idx_t aclcur_idx_of(
		aclcur_id_t			c_id,
		const x_aclspv_ctx* ae2f_restrict h_ctx
		);

/** id of the node at `c_idx`, or 0 when the index is invalid. */
ae2f_ccpure aclcur_id_t aclcur_id_of_idx(
		aclcur_idx_t			c_idx,
		const x_aclspv_ctx* ae2f_restrict h_ctx
		);

/** 
 * sets the c's cursor to c_cur.
 * when c_cur is null cursor it changes none of c.
 *
 * returns
 * : null cursor `clang_getNullCursor` when no id was found.
 * : a cursor it have previously had.
 * */
CXCursor aclcur_set_cxcursor(aclcur_id_t c, const CXCursor c_cur, h_aclspv_ctx_t h_ctx);

#endif
