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

#include "./specop.h"
#include <aclty.h>
#include <aclctx/err.h>
#include <aclmem.h>
#include <ae2f/cc/assume.h>
#include <aclutil/emitx.h>

static aclspv_id_t s_app(
		const aclspv_wrd_t* ae2f_restrict	rd_wrds,
		aclspv_wrdcount_t			c_num_wrd,
		h_aclspv_ctx_t				h_ctx
		) {
	const aclspv_wrd_t anchour = h_ctx->m_count.m_types;
	aclspv_wrd_t* ae2f_restrict wr;
	ae2f_assume(h_ctx);
	ae2f_ifezerr(h_ctx->m_count.m_types = aclutil_emit_wrd(
				&h_ctx->m_section.m_types
				, h_ctx->m_count.m_types + c_num_wrd - 1
				, 0
				)) {
		_aclctx_err(h_ctx, ACLSPV_COMPILE_ALLOC_FAILED);
		return 0;
	}

	wr = &aclutil_get_wrd_of_vec(&h_ctx->m_section.m_types)[anchour];
	aclmemcpy(wr, rd_wrds, c_num_wrd * (aclspv_sz_t)sizeof(aclspv_wrd_t));

	return wr[2] = h_ctx->m_id_rsvd++;
}

static const ae2f_ccpure aclspv_wrd_t* s_cmp_advance(
		const aclspv_wrd_t* ae2f_restrict rd_existing,
		const aclspv_wrd_t* ae2f_restrict rd_new,
		aclspv_wrd_t			c_num_new
		) {
	const aclspv_wrd_t* const R = rd_existing;

	unless(R[0] == rd_new[0]) {
		return R + aclspv_get_oprnd_count_for_opcode(R[0]);
	}

	unless(R[1] == rd_new[1]) {
		return R + aclspv_get_oprnd_count_for_opcode(R[0]);
	}

	ae2f_ifnezerr_strict(c_num_new < 3)
		return R + aclspv_get_oprnd_count_for_opcode(R[0]);

	c_num_new	-= 3;
	rd_existing	+= 3;
	rd_new		+= 3;

	while(c_num_new --> 0) {
		if((*rd_existing++) != (*rd_new++))
			return R + aclspv_get_oprnd_count_for_opcode(R[0]);
	}

	return R;
}

#include <aclutil/op.h>

static void s_sort(aclspv_wrd_t* ae2f_restrict rdwr_operands, const aclspv_wrd_t c) {
	aclspv_wrd_t i;
	for(i = 1; i < c; ++i) {
		const aclspv_wrd_t k = rdwr_operands[i];
		aclspv_wrd_t j = i;

		while(j && rdwr_operands[j - 1] > k) {
			rdwr_operands[j] = rdwr_operands[j - 1];
			--j;
		}

		rdwr_operands[j] = k;
	}
}

aclspv_id_t	aclconst_specop(
		aclspv_wrd_t* ae2f_restrict	rd_wrds,
		aclspv_wrdcount_t			c_num_wrd,
		h_aclspv_ctx_t				h_ctx
		) {
	const aclspv_wrd_t* ae2f_restrict pool
		= aclutil_get_wrd_of_vec(&h_ctx->m_section.m_types);

	const aclspv_wrd_t* anchour, * pool0 = pool;

	/** the result type is word 1 of every SpecConstantOp shape; make it the
	 * emitted id before dedup or append. */
	rd_wrds[1] = aclty_type_id(rd_wrds[1], h_ctx);

#if	__ACLSPV_CHECK_EXTRA
	ae2f_ifnezerr_strict(c_num_wrd < 4) {
		err_puts("this is constant op. should be more than 3.\n");
		return 0;
	}
#else
	ae2f_assume(c_num_wrd >= 4);
#endif

	unless(aclutil_op_ordered(rd_wrds[3]))
		s_sort(rd_wrds + 4, c_num_wrd - 4);

	/** FIXME: later pointer - pointer overflowing */
	while(
			(anchour = s_cmp_advance(pool, rd_wrds, c_num_wrd)) != pool
			&& (aclspv_wrd_t)(anchour - pool0) < h_ctx->m_count.m_types)
		pool = anchour;

	if((aclspv_wrd_t)(anchour - pool0) >= h_ctx->m_count.m_types)
		return s_app(rd_wrds, c_num_wrd, h_ctx);

	return pool[2];
}
