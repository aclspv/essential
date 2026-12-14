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

/** a dominance oracle.
 *
 * the graphs are carved by hand, so the correct immediate dominators are
 * known before the analysis exists and are written down here as literal
 * expectations. that is the point: the analysis is checked against the shape
 * the source describes, not against whatever it happens to compute.
 *
 * three shapes, chosen because each catches a different mistake:
 *
 *   1. a diamond      r -> a, r -> b, a -> c, b -> c
 *      catches a pass that ignores a second predecessor (idom(c) must be r,
 *      not whichever arm was visited first).
 *
 *   2. a while loop   r -> h, h ->> b (true), h -> x (false), b -> h
 *      catches a pass that treats the back edge as a tree edge, and pins the
 *      loop header's idom to the block outside it.
 *
 *   3. an if/else     r -> a (true), r -> b (false), a -> m, b -> m
 *      catches a pass that takes the merge block for the if block.
 *
 * every graph starts from aclcur_cfg_root, which makes the root cursor node 0
 * (see aclcur_cfg_root) — the analysis keys on that.
 * */

#include <aclspv.h>

#include "../../lib/aclcur/common.h"
#include "../../lib/aclcur/lbl/dom.h"
#include "../../lib/aclcur/lbl/reach.h"

#include <acltest/onefile.h>

#include <stdio.h>
#include <string.h>

#define	CHECK(c)	do { \
	if(!(c)) { \
		fprintf(stderr, "fail: %s:%d  %s\n", __FILE__, __LINE__, #c); \
		return 1; \
	} \
} while(0)

/** carve a block the way the frontend does: the id is reserved, the jump that
 * targets it is carved in the currently open block, then the label itself. the
 * jump is what makes the block emit-live (see aclcur_ssa_lbl_live). */
static aclcur_lblid_t s_open(aclspv_id_t c_id, h_aclspv_ctx_t h_ctx) {
	ae2f_ifezerr(aclcur_cfg_jmp(c_id, h_ctx))
		return 0;

	return aclcur_cfg_lbl(c_id, h_ctx);
}

/** a conditional branch in the open block: true and false targets, and the
 * merge / continue a structured terminator would name (0 for a plain one). */
static aclspv_bool_t s_jc(
		aclspv_id_t	c_true,
		aclspv_id_t	c_false,
		aclspv_id_t	c_merge,
		aclspv_id_t	c_continue,
		h_aclspv_ctx_t	h_ctx
		) {
	/** the condition operand is only needed to make the node look like a
	 * real branch; a literal register keeps it self-contained. */
	return aclcur_cfg_jc(
			ACLSPV_ID_BOOL
			, c_true
			, c_false
			, 0, 0
			, c_merge
			, c_continue
			, 0
			, h_ctx
			) != 0;
}

/** assert the cycle-membership of c_lbl. */
static int s_check_cycle(
		aclspv_id_t	c_lbl,
		aclspv_bool_t	c_expect,
		const char*	c_what,
		h_aclspv_ctx_t	h_ctx
		) {
	const aclspv_bool_t c_got = aclcur_dom_in_cycle(c_lbl, h_ctx);

	if(c_got != c_expect) {
		fprintf(stderr, "%s: in_cycle(%u) = %d, want %d\n"
				, c_what, (unsigned)c_lbl, (int)c_got, (int)c_expect);
		return 1;
	}

	return 0;
}

/** assert the innermost loop header of c_lbl is c_expect (0: in no loop). */
static int s_check_loop(
		aclspv_id_t	c_lbl,
		aclspv_id_t	c_expect,
		const char*	c_what,
		h_aclspv_ctx_t	h_ctx
		) {
	const aclcur_lblid_t c_got = aclcur_dom_loop_header(c_lbl, h_ctx);

	if(c_got != c_expect) {
		fprintf(stderr, "%s: loop_header(%u) = %u, want %u\n"
				, c_what
				, (unsigned)c_lbl
				, (unsigned)c_got
				, (unsigned)c_expect);
		return 1;
	}

	return 0;
}

/** assert the idom of c_lbl is c_expect_idom (0 meaning "the root"). */
static int s_check_idom(
		aclspv_id_t	c_lbl,
		aclspv_id_t	c_expect_idom,
		const char*	c_what,
		h_aclspv_ctx_t	h_ctx
		) {
	const aclcur_dom_blk_t* p = aclcur_dom_find(c_lbl, h_ctx);

	if(!p) {
		fprintf(stderr, "%s: no record for block id %u\n"
				, c_what, (unsigned)c_lbl);
		return 1;
	}

	if(p->m_idom != c_expect_idom) {
		fprintf(stderr, "%s: idom(%u) = %u, want %u\n"
				, c_what
				, (unsigned)c_lbl
				, (unsigned)p->m_idom
				, (unsigned)c_expect_idom);
		return 1;
	}

	return 0;
}

/* ================================================================== */

/** 1. diamond.  r -> a, r -> b, a -> c, b -> c
 *
 *   idom(a) = r, idom(b) = r, and idom(c) = r because c is reached from two
 *   blocks neither of which dominates the other. */
static int s_diamond(void) {
	x_aclspv_ctx	ctx;
	aclspv_usrcfg_t	cfg;
	aclcur_lblid_t	r;
	aclspv_id_t	c_a, c_b, c_c;

	memset(&cfg, 0, sizeof(cfg));
	CHECK(!aclspv_init_ctx(&ctx, &cfg));
	CHECK(r = aclcur_cfg_root(ACLSPV_ID_VOID, &ctx));
	CHECK(r);

	/** r branches to a and b. */
	c_a = 100; c_b = 101; c_c = 102;
	CHECK(s_jc(c_a, c_b, c_c, 0, &ctx));

	/** a is already branched to by the root's conditional, so it is opened
	 * LITERALLY: aclcur_cfg_lbl alone, with no extra targeting jump. a
	 * second jump would be a second node in the previous block's region and
	 * the single retraction aclcur_cfg_lbl performs cannot separate them. */
	CHECK(aclcur_cfg_lbl(c_a, &ctx) == c_a);
	CHECK(aclcur_cfg_jmp(c_c, &ctx));

	/** b: same. */
	CHECK(aclcur_cfg_lbl(c_b, &ctx) == c_b);
	CHECK(aclcur_cfg_jmp(c_c, &ctx));

	/** c: the merge, with no terminator after it. */
	CHECK(aclcur_cfg_lbl(c_c, &ctx) == c_c);

	CHECK(aclcur_dom_build(&ctx) >= 4);

	if(s_check_idom(c_a, aclcur_get_node_idx(ACLCUR_IDX_ROOT, &ctx)->m_id, "diamond/a", &ctx)) return 1;
	if(s_check_idom(c_b, aclcur_get_node_idx(ACLCUR_IDX_ROOT, &ctx)->m_id, "diamond/b", &ctx)) return 1;
	if(s_check_idom(c_c, aclcur_get_node_idx(ACLCUR_IDX_ROOT, &ctx)->m_id, "diamond/c", &ctx)) return 1;

	/** c is dominated by r, not by either arm. */
	{
		const aclspv_id_t c_root = aclcur_get_node_idx(ACLCUR_IDX_ROOT, &ctx)->m_id;

		CHECK(aclcur_dom_dominates(c_root, c_c, &ctx));
		CHECK(!aclcur_dom_dominates(c_a, c_c, &ctx));
		CHECK(!aclcur_dom_dominates(c_b, c_c, &ctx));
	}

	/** a diamond has no back edge: nothing is in a cycle. */
	if(s_check_cycle(c_a, 0, "diamond/a", &ctx)) return 1;
	if(s_check_cycle(c_b, 0, "diamond/b", &ctx)) return 1;
	if(s_check_cycle(c_c, 0, "diamond/c", &ctx)) return 1;

	aclspv_fini_ctx(&ctx);
	return 0;
}

/** 2. while loop.  r -> h; h ->> b (true) / x (false); b -> h
 *
 *   the header h is dominated by r, the body b by h, and the back edge
 *   b -> h must not make b an ancestor of h. */
static int s_loop(void) {
	x_aclspv_ctx	ctx;
	aclspv_usrcfg_t	cfg;
	aclspv_id_t	c_h = 200, c_b = 201, c_x = 202;
	aclspv_id_t	c_root;

	memset(&cfg, 0, sizeof(cfg));
	CHECK(!aclspv_init_ctx(&ctx, &cfg));
	CHECK(aclcur_cfg_root(ACLSPV_ID_VOID, &ctx));
	c_root = aclcur_get_node_idx(ACLCUR_IDX_ROOT, &ctx)->m_id;

	/** r jumps to the header. */
	CHECK(s_open(c_h, &ctx));

	/** header: true -> body, false -> exit, with the loop's merge at the exit
	 * and the continue target on the back edge. */
	CHECK(s_jc(c_b, c_x, c_x, c_h, &ctx));

	/** body: the header's conditional already branches here, so the block is
	 * opened literally and its single terminator is the back edge. */
	CHECK(aclcur_cfg_lbl(c_b, &ctx) == c_b);
	CHECK(aclcur_cfg_jmp(c_h, &ctx));

	/** exit, likewise already targeted by the header's false edge. */
	CHECK(aclcur_cfg_lbl(c_x, &ctx) == c_x);

	CHECK(aclcur_dom_build(&ctx) >= 4);

	if(s_check_idom(c_h, c_root, "loop/h", &ctx)) return 1;
	if(s_check_idom(c_b, c_h, "loop/b", &ctx)) return 1;
	if(s_check_idom(c_x, c_h, "loop/x", &ctx)) return 1;

	/** the header dominates its body and the exit; the body dominates
	 * neither the header nor the exit. */
	CHECK(aclcur_dom_dominates(c_h, c_b, &ctx));
	CHECK(aclcur_dom_dominates(c_h, c_x, &ctx));
	CHECK(!aclcur_dom_dominates(c_b, c_h, &ctx));
	CHECK(!aclcur_dom_dominates(c_x, c_b, &ctx));

	/** the back edge b -> h is proven at both ends: h is the header and b
	 * the latch. the exit answers false — and so would a body block that is
	 * neither end, which is why the query is documented as a sufficient
	 * half rather than an exact answer. */
	if(s_check_cycle(c_h, 1, "loop/h", &ctx)) return 1;
	if(s_check_cycle(c_b, 1, "loop/b", &ctx)) return 1;
	if(s_check_cycle(c_x, 0, "loop/x", &ctx)) return 1;

	/** the natural loop is { h, b }: the header and the body are members and
	 * name h as their innermost header; the exit is in no loop at all. this
	 * is the exactness claim — the body is settled by DOMINANCE (h dominates
	 * b), not by a reachability walk, and the exit is excluded because h
	 * does not dominate it. */
	if(s_check_loop(c_h, c_h, "loop/h", &ctx)) return 1;
	if(s_check_loop(c_b, c_h, "loop/b", &ctx)) return 1;
	if(s_check_loop(c_x, 0, "loop/x", &ctx)) return 1;


	aclspv_fini_ctx(&ctx);
	return 0;
}

/** 3. the root itself.  a single block function.
 *
 *   the root has no idom, and dominates only itself. */
static int s_root(void) {
	x_aclspv_ctx	ctx;
	aclspv_usrcfg_t	cfg;
	aclspv_id_t	c_root;

	memset(&cfg, 0, sizeof(cfg));
	CHECK(!aclspv_init_ctx(&ctx, &cfg));
	CHECK(aclcur_cfg_root(ACLSPV_ID_VOID, &ctx));
	c_root = aclcur_get_node_idx(ACLCUR_IDX_ROOT, &ctx)->m_id;

	CHECK(aclcur_dom_build(&ctx) >= 1);

	if(s_check_idom(c_root, 0, "root/idom", &ctx)) return 1;

	CHECK(aclcur_dom_dominates(c_root, c_root, &ctx));

	aclspv_fini_ctx(&ctx);
	return 0;
}

/** 3b. the rewired query agrees with the walk.
 *
 * aclcur_lbl_in_cycle now consults the bundle first and falls back to its
 * depth-first walk. the two must never disagree — a bundle answer of "in a
 * cycle" for a block the walk calls outside one, or vice versa, would be a
 * miscompile in whichever caller trusted it.
 *
 * both states are checked: with no bundle (the mid-carve case, where the
 * walk is the only answer) and with a current one. */
static int s_agree(void) {
	x_aclspv_ctx	ctx;
	aclspv_usrcfg_t	cfg;
	aclspv_id_t	c_h = 400, c_b = 401, c_x = 402;
	aclspv_id_t	c_ids[3];
	int		k;

	memset(&cfg, 0, sizeof(cfg));
	CHECK(!aclspv_init_ctx(&ctx, &cfg));
	CHECK(aclcur_cfg_root(ACLSPV_ID_VOID, &ctx));

	/** r -> h; h ->> b / x; b -> h */
	CHECK(s_open(c_h, &ctx));
	CHECK(s_jc(c_b, c_x, c_x, c_h, &ctx));
	CHECK(aclcur_cfg_lbl(c_b, &ctx) == c_b);
	CHECK(aclcur_cfg_jmp(c_h, &ctx));
	CHECK(aclcur_cfg_lbl(c_x, &ctx) == c_x);

	c_ids[0] = c_h;
	c_ids[1] = c_b;
	c_ids[2] = c_x;

	/** no bundle: the walk must answer, and must be right. */
	for(k = 0; k < 3; ++k) {
		const aclspv_bool_t c_want = (c_ids[k] != c_x);

		if(aclcur_lbl_in_cycle(c_ids[k], &ctx) != c_want) {
			fprintf(stderr, "agree/no-bundle: block %u wrong\n", (unsigned)c_ids[k]);
			return 1;
		}
	}

	/** with a current bundle, every answer must be UNCHANGED. */
	CHECK(aclcur_dom_build(&ctx) >= 3);

	for(k = 0; k < 3; ++k) {
		const aclspv_bool_t c_want = (c_ids[k] != c_x);

		if(aclcur_lbl_in_cycle(c_ids[k], &ctx) != c_want) {
			fprintf(stderr, "agree/with-bundle: block %u wrong\n", (unsigned)c_ids[k]);
			return 1;
		}
	}

	aclspv_fini_ctx(&ctx);
	return 0;
}

/** 2b. a NESTED loop names the innermost header.
 *
 *   r -> oh; oh ->> ob / ox ; ob -> ih ; ih ->> ib / ibx ; ib -> ih ; ibx -> ob
 *
 *   the inner header ih and body ib are dominated by BOTH oh and ih. the
 *   bundle must report ih for them (the inner loop), not oh — otherwise an
 *   inner loop's optimisation would be attributed to the outer one. */
static int s_nested(void) {
	x_aclspv_ctx	ctx;
	aclspv_usrcfg_t	cfg;
	aclspv_id_t	c_oh = 500, c_ob = 501, c_ox = 502;
	aclspv_id_t	c_ih = 503, c_ib = 504, c_ibx = 505;

	memset(&cfg, 0, sizeof(cfg));
	CHECK(!aclspv_init_ctx(&ctx, &cfg));
	CHECK(aclcur_cfg_root(ACLSPV_ID_VOID, &ctx));

	/** r -> outer header. */
	CHECK(s_open(c_oh, &ctx));

	/** outer header: body or exit, loop merge at the exit. */
	CHECK(s_jc(c_ob, c_ox, c_ox, c_oh, &ctx));

	/** outer body: enters the inner loop. */
	CHECK(aclcur_cfg_lbl(c_ob, &ctx) == c_ob);
	CHECK(aclcur_cfg_jmp(c_ih, &ctx));

	/** inner header: inner body or inner exit. */
	CHECK(aclcur_cfg_lbl(c_ih, &ctx) == c_ih);
	CHECK(s_jc(c_ib, c_ibx, c_ibx, c_ih, &ctx));

	/** inner body: back edge to the inner header. */
	CHECK(aclcur_cfg_lbl(c_ib, &ctx) == c_ib);
	CHECK(aclcur_cfg_jmp(c_ih, &ctx));

	/** inner exit: back to the OUTER HEADER — an edge to `ob` would make
	 * `ob` the outer loop's header, since a back edge defines its target. */
	CHECK(aclcur_cfg_lbl(c_ibx, &ctx) == c_ibx);
	CHECK(aclcur_cfg_jmp(c_oh, &ctx));

	/** outer exit. */
	CHECK(aclcur_cfg_lbl(c_ox, &ctx) == c_ox);

	CHECK(aclcur_dom_build(&ctx) >= 6);

	/** the inner loop owns its own header and body. */
	if(s_check_loop(c_ih, c_ih, "nested/ih", &ctx)) return 1;
	if(s_check_loop(c_ib, c_ih, "nested/ib", &ctx)) return 1;

	/** the outer body belongs to the outer loop (the inner loop's exit feeds
	 * it, but it is not dominated by ih). */
	if(s_check_loop(c_ob, c_oh, "nested/ob", &ctx)) return 1;

	/** the inner exit is ALSO the outer latch: it carries the edge back to
	 * oh. it therefore belongs to two loops at once — ih dominates it and it
	 * reaches the inner latch, and oh dominates it and it reaches the outer
	 * latch (itself). the innermost rule reports the inner header. */
	if(s_check_loop(c_ibx, c_ih, "nested/ibx", &ctx)) return 1;

	/** the OUTER exit is in no loop at all: nothing reaches it from behind. */
	if(s_check_loop(c_ox, 0, "nested/ox", &ctx)) return 1;

	aclspv_fini_ctx(&ctx);
	return 0;
}

/** 3c. an NO-BLOCK graph is a settled answer, not a failure.
 *
 * a fresh context has no cursor at all, so there is nothing to analyse. the
 * build reports 0 blocks, and the state it leaves must be self-consistent:
 * not "ready" (there is no bundle), and NOT marked bad (nothing failed) — so a
 * later, real build on the same context is not poisoned by an earlier empty
 * one. that ordering independence is the whole point of saying it explicitly
 * rather than inheriting whatever aclcur_dom_free left behind. */
static int s_empty(void) {
	x_aclspv_ctx	ctx;
	aclspv_usrcfg_t	cfg;
	aclspv_id_t	c_root;

	memset(&cfg, 0, sizeof(cfg));
	CHECK(!aclspv_init_ctx(&ctx, &cfg));

	/** no blocks at all. */
	CHECK(aclcur_dom_build(&ctx) == 0);
	CHECK(!ctx.m_dom.m_bad);

	/** "built, and it holds no block" is a distinct state from "never
	 * built" — that is what m_built records. the count alone cannot say it,
	 * because 0 is a real cursor count. */
	CHECK(ctx.m_dom.m_built);
	CHECK(ctx.m_dom.m_from_cursor == ctx.m_num_cursor);
	CHECK(ctx.m_dom.m_num_blk == 0);

	/** ready() is TRUE: it means "the analysis describes this buffer, so a
	 * query needs no rebuild" — it does not mean "the buffer has blocks". an
	 * empty graph is described just as well as a non-empty one, and the
	 * queries answer "unknown" because there is no record to find, not
	 * because the bundle is stale. this is what makes the second build a
	 * no-op instead of a re-scan. */
	CHECK(aclcur_dom_ready(&ctx));

	/** the cached answer: a second build neither rescans nor fails. */
	CHECK(aclcur_dom_build(&ctx) == 0);
	CHECK(aclcur_dom_ready(&ctx));

	/** the pass agrees: an empty graph is not a failure. */
	CHECK(aclcur_dom_pass(&ctx) == ACLSPV_COMPILE_OK);

	/** a real graph on the SAME context still analyses, so the empty build
	 * left nothing behind that stops the next one. */
	CHECK(aclcur_cfg_root(ACLSPV_ID_VOID, &ctx));
	c_root = aclcur_get_node_idx(ACLCUR_IDX_ROOT, &ctx)->m_id;

	CHECK(aclcur_dom_build(&ctx) == 1);
	CHECK(aclcur_dom_ready(&ctx));

	if(s_check_idom(c_root, 0, "empty/root", &ctx)) return 1;

	aclspv_fini_ctx(&ctx);
	return 0;
}

/** 4. staleness: a carve after the build must retire the bundle. */
static int s_stale(void) {
	x_aclspv_ctx	ctx;
	aclspv_usrcfg_t	cfg;

	memset(&cfg, 0, sizeof(cfg));
	CHECK(!aclspv_init_ctx(&ctx, &cfg));
	CHECK(aclcur_cfg_root(ACLSPV_ID_VOID, &ctx));

	CHECK(aclcur_dom_build(&ctx) >= 1);
	CHECK(aclcur_dom_ready(&ctx));

	/** carve one more block: the bundle no longer describes the buffer. */
	CHECK(s_open(300, &ctx));
	CHECK(!aclcur_dom_ready(&ctx));

	/** and a rebuild answers again. */
	CHECK(aclcur_dom_build(&ctx) >= 2);
	CHECK(aclcur_dom_ready(&ctx));

	aclspv_fini_ctx(&ctx);
	return 0;
}

/** 5. the pass table.
 *
 * aclcur_dom_pass is registered in the analysis table of aclcur_ra_run, gated
 * on ACLSPV_CTX_FLAG0_DOM and placed BEFORE the register-allocation gate. what
 * this pins is that the row is reachable at all: with the flag set a real
 * compile runs it once per function, and with the flag clear it never runs —
 * an analysis must not run because RA does, and vice versa. */
static int s_pipeline(void) {
	static const char SRC[] =
		"typedef int i32;\n"
		"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n"
		"__attribute__((annotate(\"aclspv_wrkgroup_size(1, 1, 1)\")))\n"
		"void k(\n"
		"    __attribute__((annotate(\"aclspv_storage_class(3)\"))) i32* out\n"
		") {\n"
		"    i32 i = 0;\n"
		"    while (i < 4) { i = i + 1; }\n"
		"    *out = i;\n"
		"}\n";
	int k;

	/** off: the pass must not run. on: it must run at least once. */
	for(k = 0; k < 2; ++k) {
		x_aclspv_ctx		ctx;
		aclspv_usrcfg_t		cfg;
		struct CXUnsavedFile	files[1];
		const char*		ARG[] = {"main.c"};

		memset(&cfg, 0, sizeof(cfg));
		cfg.m_flag0 = k ? ACLSPV_CTX_FLAG0_DOM : 0;

		files[0].Contents	= SRC;
		files[0].Filename	= "main.c";
		files[0].Length		= (unsigned long)strlen(SRC);

		CHECK(!aclspv_init_ctx(&ctx, &cfg));

		if(aclspv_ctx_build3(&ctx, files, 1, ARG, 1, 0) != ACLSPV_COMPILE_OK) {
			fprintf(stderr, "pipeline: compile failed (flag=%d)\n", k);
			aclspv_fini_ctx(&ctx);
			return 1;
		}

		if(k) {
			if(!ctx.m_dom.m_num_run) {
				fputs("pipeline: DOM set but the pass never ran\n", stderr);
				aclspv_fini_ctx(&ctx);
				return 1;
			}
		}
		else if(ctx.m_dom.m_num_run) {
			fprintf(stderr, "pipeline: DOM clear but the pass ran %u time(s)\n"
					, (unsigned)ctx.m_dom.m_num_run);
			aclspv_fini_ctx(&ctx);
			return 1;
		}

		aclspv_fini_ctx(&ctx);
	}

	return 0;
}

int main(void) {
	if(s_root())	return 1;
	if(s_diamond())	return 1;
	if(s_loop())	return 1;
	if(s_agree())	return 1;
	if(s_nested())	return 1;
	if(s_empty())	return 1;
	if(s_stale())	return 1;
	if(s_pipeline())	return 1;

	puts("[dom] ok");
	return 0;
}
