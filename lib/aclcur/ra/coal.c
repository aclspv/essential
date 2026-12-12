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

#include "./coal.h"
#include "./coal_i.h"
#include "./int.h"
#include "../vtrack.h"

#include <stdio.h>

/** the cursor buffer, as a node-indexed array. the buffer is a growing vector:
 * every pointer taken into it is invalidated by a carve, so it is re-read after
 * any call that may grow it. */
static aclcur_t* s_coal_buf(h_aclspv_ctx_t h_ctx) {
	return s_get_buf((const x_aclspv_ctx*)h_ctx);
}

/** the bundle carried by h_ctx->m_ra, or 0 when none is built. */
static struct aclcur_ra* s_ra_of(h_aclspv_ctx_t h_ctx) {
	if(!h_ctx || !h_ctx->m_ra.m_p)
		return 0;
	return (struct aclcur_ra* ae2f_restrict)h_ctx->m_ra.m_p;
}

/** does any node observe c_reg's STORAGE — a LOAD of it, or a pointer taken to
 * it? a copy into such a register cannot be killed: the storage is watched. */
static aclspv_bool_t s_coal_storage_used(
		aclspv_id_t		c_reg,
		h_aclspv_ctx_t	h_ctx) {
	const aclcur_t* p_buf = s_coal_buf(h_ctx);
	aclspv_wrd_t i;

	/** node order does not matter (a pure membership scan); reversed. */
	for(i = h_ctx->m_num_cursor; i --> 0; ) {
		const aclcur_t* p = &p_buf[i];

		switch(p->m_class) {
			case ACLCUR_LOAD:
				if(p->m_d.m_load.m_reg == c_reg)
					return 1;
				break;

			case ACLCUR_OP1:
				/** SpvOpCopyObject of the register's address is how a
				 * pointer to it is spelled; op 83 is OpCopyObject. */
				if(p->m_d.m_op.m_op == 83u
						&& p->m_d.m_op.m_o[0] == c_reg)
					return 1;
				break;

			default:
				break;
		}
	}

	return 0;
}

/** the register that currently holds value c_val at cursor index c_at, walking
 * backwards from c_at: the tracked register whose cache is c_val, and that is
 * not the copy's destination itself. returns 0 when none names it. */
static aclspv_id_t s_coal_source(
		aclspv_id_t		c_dst,
		aclspv_id_t		c_val,
		aclspv_wrd_t	c_at,
		h_aclspv_ctx_t	h_ctx) {
	const aclcur_t* p_buf = s_coal_buf(h_ctx);
	aclspv_wrd_t i;

	/** the SOURCE precedes the copy, so this walk must run backwards from
	 * the copy — the one place here where order is load-bearing. */
	for(i = c_at; i --> 0; ) {
		const aclcur_t* p = &p_buf[i];

		if(p->m_class != ACLCUR_REG)
			continue;

		if(p->m_id == c_dst)
			continue;

		/** the memo lives on the register's tracker, not on the register:
		 * read it through the accessors (the TRACKED flag and m_val used to
		 * sit on the register itself, and a source tracked through the
		 * tracker was invisible to this scan). */
		if(!aclcur_reg_memo_tracked(p->m_id, h_ctx))
			continue;

		if(aclcur_reg_memo_val(p->m_id, h_ctx) == c_val)
			return p->m_id;
	}

	return 0;
}

/** the Briggs safety test for merging the destination into the source value:
 * the source must not interfere with any other value sharing a block with this
 * copy. conservative: an unknown source refuses the merge. */
static aclspv_bool_t s_coal_safe(
		aclspv_id_t		c_src_val,
		struct aclcur_ra* ae2f_restrict rd_ra,
		h_aclspv_ctx_t		h_ctx) {
	const aclcur_ra_val_t* pval;
	aclspv_wrd_t b;

	/** an unknown source cannot be reasoned about: refuse. */
	if(!c_src_val || !rd_ra)
		return 0;

	/** a value the bundle never saw is a constant or a raw operand: nothing
	 * to interfere with. */
	if(aclcur_ra_val_find(rd_ra, c_src_val) == ACLCUR_RA_NIL)
		return 1;

	pval = (const aclcur_ra_val_t* ae2f_restrict)rd_ra->m_val.m_p;

	/** every block: a pure sweep, order independent. */
	for(b = rd_ra->m_nblk; b --> 0; ) {
		const aclspv_wrd_t* row
			= aclcur_ra_bs(rd_ra->m_live, b, rd_ra->m_words);
		aclspv_wrd_t w;

		for(w = 0; w < rd_ra->m_words; ++w) {
			const aclspv_wrd_t word = row[w];
			aclspv_wrd_t i;

			if(!word)
				continue;

			for(i = 0; i < 32u; ++i) {
				const aclspv_wrd_t n = w * 32u + i;
				aclspv_id_t c_other;

				if(!(word & ((aclspv_wrd_t)1u << i)))
					continue;

				if(n >= rd_ra->m_nval)
					continue;

				c_other = pval[n].m_vid;

				/** the source is not a conflict with itself. */
				if(c_other == c_src_val)
					continue;

				if(aclcur_ra_interferes(c_src_val, c_other, h_ctx))
					return 0;
			}
		}
	}

	return 1;
}

/** try to eliminate one STORE node. returns 1 when it was killed. */
static aclspv_bool_t s_coal_store(
		aclspv_wrd_t	c_at,
		h_aclspv_ctx_t	h_ctx) {
	const aclcur_t* p_buf = s_coal_buf(h_ctx);
	const aclcur_t* p;
	aclcur_t* p_dst;
	aclspv_id_t c_dst;
	aclspv_id_t c_val;
	aclspv_id_t c_src;

	/** the buffer may have grown since the caller indexed it. */
	if(c_at >= h_ctx->m_num_cursor)
		return 0;

	p = &p_buf[c_at];

	if(p->m_class != ACLCUR_STORE)
		return 0;

	c_dst = p->m_d.m_store.m_reg;
	c_val = p->m_val;

	if(!c_dst || !c_val)
		return 0;

	/** an explicit store is a deliberate write (volatile, an escape): never
	 * a copy candidate. */
	if(p->m_flag0 & aclcur_flag0_store(ACLCUR_FLAG0_STORE_EXPLICIT))
		return 0;

	p_dst = aclcur_get_node(c_dst, h_ctx);

	ae2f_ifezerr(p_dst)
		return 0;

	ae2f_ifnezerr_strict(p_dst->m_class != ACLCUR_REG)
		return 0;

	/** a memory destination writes storage whose every reader pins the copy:
	 * leave it for the packer. */
	if(aclcur_reg_needs_memory(c_dst, h_ctx))
		return 0;

	/** an address taken or a load of the destination observes its storage
	 * even though the register itself needs none. */
	if(s_coal_storage_used(c_dst, h_ctx))
		return 0;

	c_src = s_coal_source(c_dst, c_val, c_at, h_ctx);

	if(c_src && !s_coal_safe(c_val, s_ra_of(h_ctx), h_ctx))
		return 0;

	/** kill: a RESERVED node is skipped by both the emit pass and the
	 * liveness re-collection, which is exactly "this store is not here". no
	 * reference count is touched — the value it names is still owned by the
	 * instruction that produced it. */
	{
		aclcur_t* p_kill = &s_coal_buf(h_ctx)[c_at];

		p_kill->m_class = ACLCUR_RESERVED;
	}

	return 1;
}

aclspv_compile_t	aclcur_ra_coal_run(h_aclspv_ctx_t h_ctx) {
	aclspv_wrd_t i;
	aclspv_wrd_t n_killed = 0;

	if(!h_ctx)
		return ACLSPV_COMPILE_OK;

	/** flag-gated exactly like the analysis: with the bit clear this pass
	 * does not run, and the module is byte-identical to a build without it. */
	if(!(h_ctx->m_usrcfg.m_flag0 & ACLSPV_CTX_FLAG0_RA))
		return ACLSPV_COMPILE_OK;

	/** no bundle means the analysis did not run for this function. */
	if(!h_ctx->m_ra.m_p)
		return ACLSPV_COMPILE_OK;

	/** the stores are independent, so node order does not matter: reversed. */
	for(i = h_ctx->m_num_cursor; i --> 0; ) {
		const aclcur_t* p = &s_coal_buf(h_ctx)[i];

		if(p->m_class != ACLCUR_STORE)
			continue;

		if(s_coal_store(i, h_ctx))
			(void)++n_killed;
	}

	if(h_ctx->m_usrcfg.m_flag0 & ACLSPV_CTX_FLAG0_DUMP_DIAGNOSTICS)
		fprintf(stderr, "[coal] killed %lu copies\n"
				, (unsigned long)n_killed);

	return h_ctx->m_err;
}
