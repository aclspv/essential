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

/** the cursor splice: the primitive a rewriting pass uses to put a node in the
 * MIDDLE of a block.
 *
 * WHAT THIS PINS, and why it needed a test of its own.
 *
 * a splice stages a copy of the live buffer in m_cursors_out, and the pipeline
 * then swaps that copy in. so every bookkeeping change a splice makes must land
 * on the STAGED nodes — anything written to a live node is thrown away with the
 * live buffer.
 *
 * `aclcur_splice_claim` originally counted the inserted node into its block
 * through aclcur_get_node_idx(), which reads the LIVE buffer. the increment was
 * therefore discarded by the swap, and the label's m_nop stayed one short of the
 * members it actually held. that is not a cosmetic mismatch: every block-tail
 * computation is an offset from the label node (p_lbl[m_nop - 1] — lbl/dfs.c,
 * lbl/reach.c, load.c, the SSA loop-carry and ra/live), so a short extent makes
 * each of them read the wrong node, and the failure surfaces far away in the phi
 * or SSA machinery rather than here.
 *
 * the assertion is therefore stated as an INVARIANT rather than a number: for
 * every label in the staged buffer, m_nop must equal one (the label itself) plus
 * the number of members stamped with its id. that holds for any shape the splice
 * is given, so it catches a regression without pinning an incidental count.
 * */

#include <aclspv.h>

#include "../../lib/aclcur/common.h"
#include "../../lib/aclcur/class.h"
#include "../../lib/aclcur/ra/splice.h"
#include "../../lib/aclcur/util.h"

#include <stdio.h>
#include <string.h>

#define	CHECK(c)	do { \
	if(!(c)) { \
		fprintf(stderr, "fail: %s:%d  %s\n", __FILE__, __LINE__, #c); \
		return 1; \
	} \
} while(0)

/** the staged buffer, as a node-indexed array. */
static const aclcur_t* s_staged(const x_aclspv_ctx* h_ctx, aclspv_wrd_t* wr_n) {
	*wr_n = (aclspv_wrd_t)(h_ctx->m_cursors_out.m_sz / sizeof(aclcur_t));
	return (const aclcur_t*)h_ctx->m_cursors_out.m_p;
}

/** EVERY label's extent must equal its members plus itself.
 *
 * this is the invariant the whole block-tail machinery rests on, and it is
 * stated over the STAGED buffer because that is what the swap publishes. */
static int s_extents_consistent(const x_aclspv_ctx* h_ctx) {
	aclspv_wrd_t	n;
	const aclcur_t*	p = s_staged(h_ctx, &n);
	aclspv_wrd_t	i;
	int		bad = 0;

	for(i = 0; i < n; ++i) {
		aclspv_wrd_t j;
		aclspv_wrd_t members = 0;

		if(p[i].m_class != ACLCUR_LBL)
			continue;

		for(j = 0; j < n; ++j) {
			/** the label is not its own member; every other node stamped with
			 * this id is. */
			if(j == i)
				continue;

			if(p[j].m_class == ACLCUR_LBL)
				continue;

			if(p[j].m_lbl == p[i].m_id)
				(void)++members;
		}

		if(p[i].m_d.m_lbl.m_nop != members + 1u) {
			fprintf(stderr, "block %u: m_nop=%lu, want %lu (members %lu + self)\n"
					, (unsigned)p[i].m_id
					, (unsigned long)p[i].m_d.m_lbl.m_nop
					, (unsigned long)(members + 1u)
					, (unsigned long)members);
			bad = 1;
		}
	}

	return bad;
}

/** open one block the way the frontend does: reserve the id, carve the jump
 * that targets it, then the label itself. */
static aclcur_lblid_t s_open(aclspv_id_t c_id, h_aclspv_ctx_t h_ctx) {
	/* aclcur_cfg_jmp returns the JUMP ID, not a status: zero means failure. */
	if(!aclcur_cfg_jmp(c_id, h_ctx))
		return 0;

	return aclcur_cfg_lbl(c_id, h_ctx);
}

/** a node in the block, so the extent has something to be wrong about. */
static aclspv_id_t s_node(h_aclspv_ctx_t h_ctx) {
	const aclspv_id_t c_a = aclcur_cfg_node(0, h_ctx);

	if(!c_a)
		return 0;

	return aclcur_cfg_node(0, h_ctx);
}

/** splice ONE node into the middle of a block and check the invariant. */
static int s_insert(void) {
	x_aclspv_ctx	ctx;
	aclspv_usrcfg_t	cfg;
	aclcur_lblid_t	r;
	aclspv_id_t	L = 200;
	aclcur_idx_t	at;
	aclspv_wrd_t	before;

	memset(&cfg, 0, sizeof(cfg));
	CHECK(!aclspv_init_ctx(&ctx, &cfg));

	CHECK(r = aclcur_cfg_root(ACLSPV_ID_VOID, &ctx));
	CHECK(s_open(L, &ctx) == L);

	/** two nodes, so the insertion point is genuinely interior. */
	CHECK(s_node(&ctx));
	CHECK(s_node(&ctx));

	CHECK(s_extents_consistent(&ctx) == 0);

	/** the point just after the label: still inside the block, and before the
	 * nodes it already holds. */
	at = aclcur_idx_of(L, &ctx) + 1u;
	CHECK(at != ACLCUR_IDX_INVAL);

	before = ctx.m_num_cursor;

	CHECK(!aclcur_splice_open(at, 1u, &ctx));
	CHECK(!aclcur_splice_claim(at, 900, &ctx));

	/** the staged buffer holds one more node than the live one. */
	{
		aclspv_wrd_t n;

		(void)s_staged(&ctx, &n);
		CHECK(n == before + 1u);
	}

	/** THE POINT OF THIS TEST: the increment must be on the STAGED label. */
	if(s_extents_consistent(&ctx)) {
		fputs("[splice] the inserted node was not counted into its block\n"
				, stderr);
		aclspv_fini_ctx(&ctx);
		return 1;
	}

	/** and the inserted node really is inside the block it was counted into. */
	{
		aclspv_wrd_t	n;
		const aclcur_t*	p = s_staged(&ctx, &n);

		CHECK(p[at].m_id == 900);
		CHECK(p[at].m_lbl == L);
	}

	aclspv_fini_ctx(&ctx);
	return 0;
}

/** splicing at the head of a block counts into that same block. */
static int s_insert_head(void) {
	x_aclspv_ctx	ctx;
	aclspv_usrcfg_t	cfg;
	aclspv_id_t	L = 300;
	aclcur_idx_t	at;

	memset(&cfg, 0, sizeof(cfg));
	CHECK(!aclspv_init_ctx(&ctx, &cfg));

	CHECK(aclcur_cfg_root(ACLSPV_ID_VOID, &ctx));
	CHECK(s_open(L, &ctx) == L);
	CHECK(s_node(&ctx));

	/** the label's own slot: the inserted node inherits the block it
	 * displaces. */
	at = aclcur_idx_of(L, &ctx);
	CHECK(at != ACLCUR_IDX_INVAL);

	CHECK(!aclcur_splice_open(at, 1u, &ctx));
	CHECK(!aclcur_splice_claim(at, 901, &ctx));

	if(s_extents_consistent(&ctx)) {
		fputs("[splice] a head insertion was not counted\n", stderr);
		aclspv_fini_ctx(&ctx);
		return 1;
	}

	aclspv_fini_ctx(&ctx);
	return 0;
}

/** killing a node stops it counting as a member without moving its slot. */
static int s_kill(void) {
	x_aclspv_ctx	ctx;
	aclspv_usrcfg_t	cfg;
	aclspv_id_t	L = 400;
	aclcur_idx_t	at;
	aclspv_wrd_t	n;
	const aclcur_t*	p;

	memset(&cfg, 0, sizeof(cfg));
	CHECK(!aclspv_init_ctx(&ctx, &cfg));

	CHECK(aclcur_cfg_root(ACLSPV_ID_VOID, &ctx));
	CHECK(s_open(L, &ctx) == L);
	CHECK(s_node(&ctx));

	at = aclcur_idx_of(L, &ctx) + 1u;
	CHECK(!aclcur_splice_open(at, 1u, &ctx));
	CHECK(!aclcur_splice_claim(at, 902, &ctx));

	aclcur_splice_kill(at, &ctx);

	p = s_staged(&ctx, &n);
	CHECK(p[at].m_class == ACLCUR_RESERVED);
	/** its POSITION is unchanged: block-tail offsets are positional. */
	CHECK(n >= at + 1u);

	aclspv_fini_ctx(&ctx);
	return 0;
}

/** every entry point REFUSES a slot outside the staged buffer.
 *
 * a caller can hold a stale index — one it took before an insertion shifted the
 * tail — or pass the ACLCUR_IDX_INVAL sentinel straight through. claim() writes
 * through its slot, so an unchecked index is a heap write past the buffer; open()
 * writes a whole copied buffer. both must refuse rather than trust the caller.
 * */
static int s_bounds(void) {
	x_aclspv_ctx	ctx;
	aclspv_usrcfg_t	cfg;
	aclspv_id_t	L = 600;
	aclspv_wrd_t	n;

	memset(&cfg, 0, sizeof(cfg));
	CHECK(!aclspv_init_ctx(&ctx, &cfg));

	CHECK(aclcur_cfg_root(ACLSPV_ID_VOID, &ctx));
	CHECK(s_open(L, &ctx) == L);
	CHECK(s_node(&ctx));

	/** open() rejects a point past the tail, and the sentinel. */
	CHECK(aclcur_splice_open(ACLCUR_IDX_INVAL, 1u, &ctx));
	CHECK(aclcur_splice_open(ctx.m_num_cursor + 1u, 1u, &ctx));
	/** and a zero-node splice is not a splice. */
	CHECK(aclcur_splice_open(0, 0u, &ctx));

	/** a valid open, so claim() has a staged buffer to index. */
	CHECK(!aclcur_splice_open(1u, 1u, &ctx));
	CHECK(!aclcur_splice_claim(1u, 903, &ctx));

	/** claim() rejects the sentinel and anything at or past the end. */
	n = (aclspv_wrd_t)(ctx.m_cursors_out.m_sz / sizeof(aclcur_t));

	CHECK(aclcur_splice_claim(ACLCUR_IDX_INVAL, 904, &ctx)
			== ACLSPV_COMPILE_UNHANDLED);
	CHECK(aclcur_splice_claim(n, 905, &ctx) == ACLSPV_COMPILE_UNHANDLED);
	CHECK(aclcur_splice_claim(n + 64u, 906, &ctx) == ACLSPV_COMPILE_UNHANDLED);

	/** kill() is a no-op there, not a write. */
	aclcur_splice_kill(n, &ctx);
	aclcur_splice_kill(ACLCUR_IDX_INVAL, &ctx);

	aclspv_fini_ctx(&ctx);
	return 0;
}

int main(void) {
	if(s_insert())		return 1;
	if(s_insert_head())	return 1;
	if(s_kill())		return 1;
	if(s_bounds())		return 1;

	puts("[splice] ok");
	return 0;
}
