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

/** @file aclcur/ra/stage.c
 * the editable cursor-buffer copy the guard and epilogue passes edit.
 * see ./stage.h for the contract.
 * */

#include "./stage.h"
#include "./ra_i.h"
#include "../common.h"
#include "../class.h"
#include "../util.h"

#include <aclmem.h>
#include <stdio.h>
#include <string.h>

aclspv_wrd_t	aclcur_stage_at_idx(const aclcur_stage_t* rd_st);

aclcur_t*	aclcur_stage_at(aclcur_stage_t* ae2f_restrict wr_st, aclspv_wrd_t c_at) {
	if(!wr_st || !wr_st->m_v.m_p || c_at >= wr_st->m_n)
		return 0;

	return &((aclcur_t*)wr_st->m_v.m_p)[c_at];
}

aclspv_wrd_t	aclcur_stage_find(const aclcur_stage_t* rd_st, aclspv_id_t c_id) {
	aclspv_wrd_t i;

	if(!rd_st || !rd_st->m_v.m_p || !c_id)
		return 0xFFFFFFFFu;

	for(i = 0; i < rd_st->m_n; ++i) {
		const aclcur_t* p = &((const aclcur_t*)rd_st->m_v.m_p)[i];

		if(p->m_id == c_id)
			return i;
	}

	return 0xFFFFFFFFu;
}

aclspv_bool_t	aclcur_stage_open(aclcur_stage_t* ae2f_restrict wr_st, h_aclspv_ctx_t h_ctx) {
	aclspv_wrd_t n;

	if(!wr_st || !h_ctx)
		return 1;

	aclmemzero(wr_st, sizeof(*wr_st));

	n = (aclspv_wrd_t)(h_ctx->m_cursors.m_sz / sizeof(aclcur_t));

	if(!h_ctx->m_cursors.m_p || !n)
		return 1;

	aclmem_init(&wr_st->m_v, h_ctx);

	if(s_aclmem_cgrow2(&wr_st->m_v, n, sizeof(aclcur_t), ACLSPV_COMPILE_ALLOC_FAILED)) {
		aclmem_fini(&wr_st->m_v);
		return 1;
	}

	aclmemcpy(wr_st->m_v.m_p, h_ctx->m_cursors.m_p, (aclspv_wrd_t)(n * (aclspv_wrd_t)sizeof(aclcur_t)));
	wr_st->m_n = n;
	return 0;
}

void	aclcur_stage_fini(aclcur_stage_t* ae2f_restrict wr_st) {
	if(!wr_st)
		return;

	aclmem_fini(&wr_st->m_v);
	wr_st->m_n = 0;
}

aclspv_wrd_t	aclcur_stage_append(aclcur_stage_t* ae2f_restrict wr_st, aclspv_wrd_t c_n) {
	aclspv_wrd_t at;

	if(!wr_st || !wr_st->m_v.m_ctx)
		return 0xFFFFFFFFu;

	at = wr_st->m_n;

	if(s_aclmem_cgrow2(&wr_st->m_v, at + c_n, sizeof(aclcur_t), ACLSPV_COMPILE_ALLOC_FAILED))
		return 0xFFFFFFFFu;

	aclmemzero(&((aclcur_t*)wr_st->m_v.m_p)[at], (aclspv_wrd_t)(c_n * (aclspv_wrd_t)sizeof(aclcur_t)));
	wr_st->m_n = at + c_n;
	return at;
}

aclspv_wrd_t	aclcur_stage_insert(aclcur_stage_t* ae2f_restrict wr_st, aclspv_wrd_t c_at, aclspv_wrd_t c_n) {
	aclcur_t*	p;
	aclspv_wrd_t	nold;
	aclspv_wrd_t	nnew;
	aclspv_wrd_t	i;

	if(!wr_st || !wr_st->m_v.m_ctx)
		return 0xFFFFFFFFu;

	nold = wr_st->m_n;

	if(c_at > nold)
		return 0xFFFFFFFFu;

	nnew = nold + c_n;

	if(s_aclmem_cgrow2(&wr_st->m_v, nnew, sizeof(aclcur_t), ACLSPV_COMPILE_ALLOC_FAILED))
		return 0xFFFFFFFFu;

	p = (aclcur_t*)wr_st->m_v.m_p;

	/** move the tail right first (overlapping-safe by hand). */
	for(i = nold; i-- > c_at; )
		p[i + c_n] = p[i];

	aclmemzero(&p[c_at], (aclspv_wrd_t)(c_n * (aclspv_wrd_t)sizeof(aclcur_t)));
	wr_st->m_n = nnew;

	/** every REG's m_id_box is a PHYSICAL index into the buffer and shifts
	 * like aclcur_splice_open translates it. */
	for(i = 0; i < nnew; ++i) {
		aclcur_t* q = &p[i];

		if(q->m_class != ACLCUR_REG)
			continue;

		if(q->m_d.m_reg.m_id_box == ACLCUR_IDX_INVAL)
			continue;

		if(q->m_d.m_reg.m_id_box >= c_at)
			q->m_d.m_reg.m_id_box += c_n;
	}

	return c_at;
}

aclspv_wrd_t	aclcur_stage_move(aclcur_stage_t* ae2f_restrict wr_st, aclspv_wrd_t c_lo, aclspv_wrd_t c_hi, aclspv_wrd_t c_dst) {
	aclcur_t*	p;
	aclspv_wrd_t	len;
	aclspv_wrd_t	i;
	x_aclspv_vec	tmp;
	aclcur_t*	qtmp;

	if(!wr_st || !wr_st->m_v.m_p)
		return 0xFFFFFFFFu;

	if(c_hi <= c_lo || c_hi > wr_st->m_n || c_dst > c_lo)
		return 0xFFFFFFFFu;

	if(c_dst == c_lo)
		return c_lo;

	len = c_hi - c_lo;
	p = (aclcur_t*)wr_st->m_v.m_p;

	/* stash the moved range: the shift below overwrites it. */
	aclmem_init(&tmp, wr_st->m_v.m_ctx);

	if(s_aclmem_cgrow2(&tmp, len, sizeof(aclcur_t), ACLSPV_COMPILE_ALLOC_FAILED))
		return 0xFFFFFFFFu;

	qtmp = (aclcur_t*)tmp.m_p;
	aclmemcpy(qtmp, p + c_lo, (aclspv_wrd_t)(len * (aclspv_wrd_t)sizeof(aclcur_t)));

	/* shift [c_dst, c_lo) right by len, from the back. */
	i = c_lo;
	while(i > c_dst) {
		--i;
		p[i + len] = p[i];
	}

	/* copy the stash to its new home. */
	aclmemcpy(p + c_dst, qtmp, (aclspv_wrd_t)(len * (aclspv_wrd_t)sizeof(aclcur_t)));

	/** a REG's m_id_box names a BOX node by index. boxes sit before c_dst in
	 * every loop-vectorisation layout, so they did not move; but translate
	 * defensively: an index in the shifted region [c_dst, c_lo) grew by len. */
	for(i = 0; i < wr_st->m_n; ++i) {
		aclcur_t* q = &p[i];

		if(q->m_class != ACLCUR_REG)
			continue;

		if(q->m_d.m_reg.m_id_box == ACLCUR_IDX_INVAL)
			continue;

		if(q->m_d.m_reg.m_id_box >= c_dst && q->m_d.m_reg.m_id_box < c_lo)
			q->m_d.m_reg.m_id_box += len;
	}

	aclmem_fini(&tmp);
	return c_dst;
}

aclspv_bool_t	aclcur_stage_publish(aclcur_stage_t* ae2f_restrict wr_st, h_aclspv_ctx_t h_ctx) {
	if(!wr_st || !h_ctx || !wr_st->m_v.m_p || !wr_st->m_n)
		return 1;

	/** the staging buffer must hold exactly wr_st->m_n nodes. a previous
	 * pass may have left the vec in a different shape; reset it. */
	if(h_ctx->m_cursors_out.m_ctx) {
		aclmem_fini(&h_ctx->m_cursors_out);
	}

	aclmem_init(&h_ctx->m_cursors_out, h_ctx);

	if(s_aclmem_cgrow2(&h_ctx->m_cursors_out
				, wr_st->m_n
				, sizeof(aclcur_t)
				, ACLSPV_COMPILE_ALLOC_FAILED))
		return 1;

	aclmemcpy(h_ctx->m_cursors_out.m_p, wr_st->m_v.m_p, (aclspv_wrd_t)(wr_st->m_n * (aclspv_wrd_t)sizeof(aclcur_t)));

	/** the root label's m_idx_cur is the cursor-buffer index of the "open"
	 * block the emit pass closes with a fall-off terminator. the staged
	 * buffer has a different layout, so re-point it at the LAST block. */
	{
		aclcur_t* p = (aclcur_t*)h_ctx->m_cursors_out.m_p;
		aclspv_wrd_t i;
		aclspv_wrd_t last_lbl = ACLCUR_IDX_INVAL;
		aclspv_wrd_t root = ACLCUR_IDX_INVAL;

		for(i = 0; i < wr_st->m_n; ++i) {
			if(p[i].m_class != ACLCUR_LBL)
				continue;

			if(p[i].m_flag0 & aclcur_flag0_lbl(ACLCUR_FLAG0_LBL_ROOT))
				root = i;

			last_lbl = i;
		}

		if(root != ACLCUR_IDX_INVAL && last_lbl != ACLCUR_IDX_INVAL)
			p[root].m_d.m_lbl.m_idx_cur = last_lbl;
	}

	return 0;
}

void	aclcur_stage_ref(aclcur_stage_t* ae2f_restrict wr_st, aclspv_id_t c_id) {
	aclspv_wrd_t at;

	if(!wr_st || !c_id)
		return;

	at = aclcur_stage_find(wr_st, c_id);

	if(at != 0xFFFFFFFFu)
		(void)++((aclcur_t*)wr_st->m_v.m_p)[at].m_num_ref;
}
