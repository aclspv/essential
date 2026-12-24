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

/** @file aclcur/ra/vecsurg.h
 * the staging helpers the guard (pass 3) and epilogue (pass 4) passes share:
 * reading a loop's shape out of the staged buffer, building the synthetic
 * blocks' nodes, and cloning a body block under fresh ids.
 *
 * all helpers work on an aclcur_stage_t (the editable copy of the cursor
 * buffer, see ./stage.h): the passes edit the copy and publish it.
 * */

#ifndef	aclcur_ra_vecsurg_h
#define	aclcur_ra_vecsurg_h

#include "./loopvec_i.h"
#include "./stage.h"
#include "../load/get.h"

#include <aclctx/id.h>
#include <aclty.h>
#include <aclval.h>
#include <aclmem.h>

/** the block helpers are shared with the epilogue pass. */
aclspv_wrd_t	aclcur_vs_lbl_at(const aclcur_stage_t* rd_st, aclcur_lblid_t c_lbl);
aclcur_lblid_t	aclcur_vs_blk_of(const aclcur_stage_t* rd_st, aclspv_wrd_t c_at);
aclspv_wrd_t	aclcur_vs_blk_end(const aclcur_stage_t* rd_st, aclspv_wrd_t c_lbl_at);
void		aclcur_vs_count_member(aclcur_stage_t* wr_st, aclcur_lblid_t c_lbl);
void		aclcur_vs_lbl_init(aclcur_t* p, aclcur_lblid_t c_id, aclspv_wrd_t c_ref);
void		aclcur_vs_op2_init(aclcur_t* p, aclspv_vid_t c_id, aclcur_lblid_t c_lbl
		, aclty_id_t c_ty, aclspv_wrd_t c_op, aclspv_vid_t c_o0, aclspv_vid_t c_o1);
void		aclcur_vs_phi_init(aclcur_t* p, aclspv_vid_t c_id, aclcur_lblid_t c_lbl
		, aclty_id_t c_ty, aclspv_vid_t c_val, aclcur_lblid_t c_pred
		, aclcur_phinid_t c_head);
aclspv_bool_t	aclcur_vs_close_exit(aclcur_stage_t* wr_st, aclcur_lblid_t c_exit
		, h_aclspv_ctx_t h_ctx);
aclspv_wrd_t	aclcur_vs_clone_block(aclcur_stage_t* wr_st, aclspv_wrd_t c_lo
		, aclspv_wrd_t c_hi, aclspv_vid_t c_old_idx, aclspv_vid_t c_new_idx
		, aclcur_lblid_t c_new_lbl, h_aclspv_ctx_t h_ctx);
aclspv_bool_t	aclcur_vs_is_lit_one(aclspv_vid_t c_val, h_aclspv_ctx_t h_ctx
		, aclspv_vid_t* wr_lit);

/** what the two rewriting passes found out about ONE candidate's loop. */
typedef struct aclcur_vs_shape {
	/** the loop header label id */
	aclcur_lblid_t	m_header;
	/** stage index of the header label */
	aclspv_wrd_t	m_hd_idx;
	/** the unique out-of-loop predecessor */
	aclcur_lblid_t	m_pre;
	/** stage index of the preheader's J */
	aclspv_wrd_t	m_pre_term_at;
	aclcur_lblid_t	m_body;
	aclcur_lblid_t	m_latch;
	aclcur_lblid_t	m_exit;
	aclspv_wrd_t	m_body_lo;
	aclspv_wrd_t	m_body_hi;
	/** header phi's preheader operand */
	aclspv_vid_t	m_init;	
	/** stage index of that phi entry */
	aclspv_wrd_t	m_phi_pre_at;
	/** value id of the literal step 1 */
	aclspv_vid_t	m_step;
	aclspv_vid_t	m_iv_next;
} aclcur_vs_shape_t;

/** read the canonical loop shape of one candidate from the staged buffer. */
aclspv_bool_t	aclcur_vs_shape_of(aclcur_vec_cand_t* rd_c
		, const aclcur_stage_t* rd_st
		, aclcur_vs_shape_t* wr_sh
		, h_aclspv_ctx_t h_ctx);

#endif
