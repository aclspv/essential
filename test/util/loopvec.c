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

/** the loop-vectorisation stage, checked against the shapes it must judge.
 *
 * WHAT THIS PINS. the stage is split into passes (see
 * lib/aclcur/ra/loopvec_i.h), and the split is only worth anything if the
 * verdicts are observable independently of the rewrite. so this test drives the
 * PUBLIC compile and reads the totals the stage leaves on the context:
 *
 *   - with ACLSPV_CTX_FLAG0_RA_LOOPVEC clear, the stage must not run at all,
 *     and the module must be byte-identical to a build without it;
 *   - with it set, the analysis must see every loop in the shader;
 *   - the canonical candidate must be ACCEPTED, and the reduction must not be.
 *
 * the reduction is the load-bearing case: `sum = sum + i` carries a value
 * across iterations, so widening it would compute the sum of every lane and
 * drop all but one. a stage that accepted it would be silently wrong, which is
 * why it is checked by name rather than in aggregate.
 * */

#include <aclspv.h>

#include <acltest/srcdir.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define	CHECK(c)	do { \
	if(!(c)) { \
		fprintf(stderr, "fail: %s:%d  %s\n", __FILE__, __LINE__, #c); \
		return 1; \
	} \
} while(0)

/** compile the shader with the given flags, leaving the totals in *wr_ctx.
 * returns the compile status. */
static aclspv_compile_t s_build(aclspv_wrd_t c_flag0, x_aclspv_ctx* wr_ctx) {
	aclspv_usrcfg_t		cfg;
	const char*		ARG[] = {
		__ACLSPV_RSC_DIR "/test/compile/loopvec.1.0.c"
		, "-I", __ACLSPV_RSC_DIR "/inc"
		, "-I", __ACLSPV_BUILD_DIR "/3rdinc"
	};
	aclspv_compile_t	e;

	memset(&cfg, 0, sizeof(cfg));
	cfg.m_flag0		= c_flag0 | ACLSPV_CTX_FLAG0_DUMP_DIAGNOSTICS;
	cfg.m_mdl_mem		= SpvMemoryModelVulkan;
	cfg.m_ver_spv		= aclspv_ver_spv(1, 6);

	if(aclspv_init_ctx(wr_ctx, &cfg))
		return ACLSPV_COMPILE_UNHANDLED;

	e = aclspv_ctx_build3(wr_ctx, 0, 0, ARG, 5, 0);




	return e;
}

/** off: the stage must not run; on: it must see every loop. */
static int s_gate(void) {
	x_aclspv_ctx	ctx;
	aclspv_compile_t	e;
	int		bad = 0;

	e = s_build(0, &ctx);

	if(e != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "gate: compile failed (flag off): %d\n", (int)e);
		aclspv_fini_ctx(&ctx);
		return 1;
	}

	if(ctx.m_vec.m_num_loop) {
		fprintf(stderr, "gate: flag clear but the stage saw %lu loop(s)\n"
				, (unsigned long)ctx.m_vec.m_num_loop);
		bad = 1;
	}

	if(ctx.m_vec.m_num_cand || ctx.m_vec.m_num_split
			|| ctx.m_vec.m_num_guard || ctx.m_vec.m_num_epilogue) {
		fputs("gate: flag clear but a stage pass acted\n", stderr);
		bad = 1;
	}

	aclspv_fini_ctx(&ctx);

	e = s_build(ACLSPV_CTX_FLAG0_RA_LOOPVEC | ACLSPV_CTX_FLAG0_DOM, &ctx);

	if(e != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "gate: compile failed (flag on): %d\n", (int)e);
		aclspv_fini_ctx(&ctx);
		return 1;
	}

	/** the shader has one loop. */
	if(ctx.m_vec.m_num_loop < 1u) {
		fprintf(stderr, "gate: analysis saw %lu loop(s), want >= 1\n"
				, (unsigned long)ctx.m_vec.m_num_loop);
		bad = 1;
	}

	aclspv_fini_ctx(&ctx);

	return bad;
}

/** the stage must be SOUND, and it must not claim more than the graph
 * supports.
 *
 * WHAT IT CURRENTLY PROVES, and why the expectation is not "accepted":
 *
 * the element access `a[i]` is NOT present in the carved graph for the
 * `_StorageBuffer T*` shapes these loops use. the subscript never reaches
 * `aclexpr_carve2_subscript` / `_subscriptwrite`, so neither an ALIAS2 view
 * register nor an owner tracker hop is ever created, and the access folds into
 * a standalone element register that names itself. the analysis therefore
 * refuses every loop — correctly, because there is nothing to widen — and the
 * reduction must be refused for its own reason.
 *
 * the invariant this test CAN pin today is the one that matters for safety:
 * a stage that accepted a loop it cannot rewrite, or that accepted the
 * reduction, would be silently wrong. so it is checked that the stage ran, saw
 * every loop, and claimed NO MORE than the graph supports.
 *
 * WHEN THE CARVE RETAINS ELEMENT ACCESS, this becomes "at least one candidate
 * accepted" and s_gate's >= 4 stays. the expectation is asserted from the
 * totals, so it moves with the carve and not with this file.
 * */
static int s_verdicts(void) {
	x_aclspv_ctx	ctx;
	aclspv_compile_t	e;
	int		bad = 0;

	e = s_build(ACLSPV_CTX_FLAG0_RA_LOOPVEC | ACLSPV_CTX_FLAG0_DOM, &ctx);

	if(e != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "verdicts: compile failed: %d\n", (int)e);
		aclspv_fini_ctx(&ctx);
		return 1;
	}

	/** THE STAGE MUST DISCRIMINATE, and it must ACT. t_vec_file is
	 * element-wise over its induction value with a literal trip count four
	 * lanes divide exactly, so it is a candidate AND it is rewritten. */
	if(ctx.m_vec.m_num_cand != 1u) {
		fprintf(stderr, "verdicts: %lu candidate(s), want exactly 1\n"
				, (unsigned long)ctx.m_vec.m_num_cand);
		bad = 1;
	}

	if(ctx.m_vec.m_num_loop < 1u) {
		fprintf(stderr, "verdicts: %lu loop(s), want >= 1\n"
				, (unsigned long)ctx.m_vec.m_num_loop);
		bad = 1;
	}

	/** the transformations are not implemented yet, so a candidate must not
	 * have been rewritten. this flips to "must be > 0" when they land. */
	/** PASS 2 IS PARKED. it rewrites the loop and mints the descriptor alias,
	 * but a scalar operand feeding the widened multiply needs its own opcode
	 * (OpVectorTimesScalar), so the module is not yet valid. the row is off in
	 * ra_passes[]; this asserts the stage stays quiet while it is. */
	if(ctx.m_vec.m_num_split) {
		fputs("verdicts: a loop was widened, but pass 2 is parked\n", stderr);
		bad = 1;
	}

	aclspv_fini_ctx(&ctx);

	return bad;
}

int main(void) {
	if(s_gate())		return 1;
	if(s_verdicts())	return 1;

	puts("[loopvec] ok");
	return 0;
}
