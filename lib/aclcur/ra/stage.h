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

/** @file aclcur/ra/stage.h
 * an EDITABLE COPY of the cursor buffer, for the rewriting passes that need
 * more than one splices' worth of surgery.
 *
 * ./splice.c inserts a fixed run of fresh nodes at ONE index. a guard or an
 * epilogue needs to add whole blocks, duplicate a block's nodes under fresh
 * ids, and redirect existing edges — several edits at several places, in one
 * atomic publish. this is that: the live buffer is copied into a growable
 * node list, the caller edits the list, and aclcur_stage_publish hands the
 * result to m_cursors_out for the pipeline swap (see ./swap.c).
 *
 * the helpers maintain the bookkeeping the emitters and the dead-block sweep
 * rely on: every node an edge or an operand names gets its m_num_ref bumped,
 * and a fresh id is drawn for every node that needs one. an edit that fails
 * leaves the LIVE graph untouched (nothing is published until the caller asks).
 * */

#ifndef	aclcur_ra_stage_h
#define	aclcur_ra_stage_h

#include <aclspv.h>
#include <aclspv/vec.h>
#include "../lbl/id.h"

/** the staged copy. m_v holds aclcur_t nodes; m_n is how many are in use. */
typedef struct aclcur_stage {
	x_aclspv_vec	m_v;
	aclspv_wrd_t	m_n;
} aclcur_stage_t;

/** copy the live cursor buffer into c_stage. @return 1 on failure. */
aclspv_bool_t	aclcur_stage_open(aclcur_stage_t* ae2f_restrict wr_st, h_aclspv_ctx_t h_ctx);

/** release the staged buffer. */
void	aclcur_stage_fini(aclcur_stage_t* ae2f_restrict wr_st);

/** the node at c_at, or 0. */
aclcur_t*	aclcur_stage_at(aclcur_stage_t* ae2f_restrict wr_st, aclspv_wrd_t c_at);

/** find the index of node id c_id in the stage, or 0xFFFFFFFF. */
aclspv_wrd_t	aclcur_stage_find(const aclcur_stage_t* rd_st, aclcur_id_t c_id);

/** append room for c_n zeroed nodes at the TAIL; returns the first index, or
 * 0xFFFFFFFF on failure. */
aclspv_wrd_t	aclcur_stage_append(aclcur_stage_t* ae2f_restrict wr_st, aclspv_wrd_t c_n);

/** insert c_n zeroed nodes at index c_at (0 <= c_at <= m_n); returns c_at,
 * or 0xFFFFFFFF on failure. indices at or past c_at shift right by c_n, and
 * every REG's m_id_box is translated like aclcur_splice_open does. */
aclspv_wrd_t	aclcur_stage_insert(aclcur_stage_t* ae2f_restrict wr_st, aclspv_wrd_t c_at, aclspv_wrd_t c_n);

/** move the node range [c_lo, c_hi) so that it starts at c_dst (c_dst must
 * be <= c_lo; a move to the tail is an append). returns the range's new first
 * index, or 0xFFFFFFFF on failure. */
aclspv_wrd_t	aclcur_stage_move(aclcur_stage_t* ae2f_restrict wr_st, aclspv_wrd_t c_lo, aclspv_wrd_t c_hi, aclspv_wrd_t c_dst);

/** publish the staged nodes as m_cursors_out (freeing any buffer a previous
 * pass left there). @return 1 on failure. the pipeline swaps it in. */
aclspv_bool_t	aclcur_stage_publish(aclcur_stage_t* ae2f_restrict wr_st, h_aclspv_ctx_t h_ctx);

/** bump the ref count of the node named by c_id (in the STAGE), if present. */
void	aclcur_stage_ref(aclcur_stage_t* ae2f_restrict wr_st, aclcur_id_t c_id);

#endif
