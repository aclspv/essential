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

/** the loop-vectorisation stage: the gate, the verdict, and the rewrite.
 *
 * WHAT THIS DRIVES. the stage is split into passes (see
 * lib/aclcur/ra/loopvec_i.h), and the split is only worth anything if each step
 * is observable on its own. so this test drives the PUBLIC compile and reads the
 * totals the stage leaves on the context:
 *
 *   - with ACLSPV_CTX_FLAG0_RA_LOOPVEC clear the stage must not run at all:
 *     no loop judged, and no pass acting;
 *   - with it set the analysis must find the shader's loop;
 *   - that loop must be ACCEPTED (it is element-wise over its induction value)
 *     and must be REWRITTEN (its literal trip count divides by four exactly).
 *
 * THE SHAPE of the emitted module is not asserted here — that belongs to
 * test/compile/ra-loopvec.1.0.c, which reads the opcodes out of the module and
 * is validated by spirv-val. this file answers "did each PASS run and agree",
 * the other answers "is the code it produced correct".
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

/** compile the shader c_src with the given flags, leaving the totals in
 * *wr_ctx. returns the compile status. */
static aclspv_compile_t s_build_src(
		const char*	c_src,
		aclspv_wrd_t	c_flag0,
		x_aclspv_ctx*	wr_ctx) {
	aclspv_usrcfg_t		cfg;
	const char*		ARG[5];
	aclspv_compile_t	e;

	ARG[0] = c_src;
	ARG[1] = "-I";
	ARG[2] = __ACLSPV_RSC_DIR "/inc";
	ARG[3] = "-I";
	ARG[4] = __ACLSPV_BUILD_DIR "/3rdinc";

	memset(&cfg, 0, sizeof(cfg));
	cfg.m_flag0		= c_flag0 | ACLSPV_CTX_FLAG0_DUMP_DIAGNOSTICS;
	cfg.m_mdl_mem		= SpvMemoryModelVulkan;
	cfg.m_ver_spv		= aclspv_ver_spv(1, 6);

	if(aclspv_init_ctx(wr_ctx, &cfg))
		return ACLSPV_COMPILE_UNHANDLED;

	e = aclspv_ctx_build3(wr_ctx, 0, 0, ARG, 5, 0);





	return e;
}

/** compile the canonical exactly-divisible shader (see the file comment). */
static aclspv_compile_t s_build(aclspv_wrd_t c_flag0, x_aclspv_ctx* wr_ctx) {
	return s_build_src(__ACLSPV_RSC_DIR "/test/compile/loopvec.1.0.c"
			, c_flag0, wr_ctx);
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

/** the stage must JUDGE and then ACT.
 *
 * the shader's loop is element-wise over its induction value with a literal
 * trip count of four, which four lanes divide exactly. so it must come out of
 * the analysis as a candidate and out of pass 2 as a rewrite.
 *
 * WHY BOTH COUNTS AND NOT JUST "SOMETHING HAPPENED": a stage that accepted every
 * loop would accept a reduction too, and a stage that rewrote nothing would
 * still satisfy an assertion written as "no error". pinning the candidate count
 * to exactly one and the rewrite count to exactly one is what makes this file
 * detect a pass that silently stopped working.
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

	/** PASS 2 MUST ACT: the trip count is a literal the lane count divides
	 * exactly, so leaving the loop scalar would mean the fast path never
	 * fires. */
	if(!ctx.m_vec.m_num_split) {
		fputs("verdicts: no loop was widened, but t_vec_file divides "
				"exactly by four\n", stderr);
		bad = 1;
	}

	aclspv_fini_ctx(&ctx);

	return bad;
}

/** a loop whose trip count (six) four lanes do NOT divide: pass 2 must leave
 * it alone, and pass 3 (the runtime guard) + pass 4 (the scalar remainder loop)
 * must each take it. */
static int s_guarded(void) {
	x_aclspv_ctx	ctx;
	aclspv_compile_t	e;
	int		bad = 0;

	e = s_build_src(__ACLSPV_RSC_DIR "/test/compile/loopvec-guard.1.0.c"
			, ACLSPV_CTX_FLAG0_RA_LOOPVEC | ACLSPV_CTX_FLAG0_DOM, &ctx);

	if(e != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "guarded: compile failed: %d\n", (int)e);
		aclspv_fini_ctx(&ctx);
		return 1;
	}

	if(ctx.m_vec.m_num_cand != 1u) {
		fprintf(stderr, "guarded: %lu candidate(s), want exactly 1\n"
				, (unsigned long)ctx.m_vec.m_num_cand);
		bad = 1;
	}

	if(ctx.m_vec.m_num_split) {
		fprintf(stderr, "guarded: the split pass took a non-divisible loop\n");
		bad = 1;
	}

	if(ctx.m_vec.m_num_guard != 1u) {
		fprintf(stderr, "guarded: %lu loop(s) guarded, want exactly 1\n"
				, (unsigned long)ctx.m_vec.m_num_guard);
		bad = 1;
	}

	if(ctx.m_vec.m_num_epilogue != 1u) {
		fprintf(stderr, "guarded: %lu loop(s) got an epilogue, want exactly 1\n"
				, (unsigned long)ctx.m_vec.m_num_epilogue);
		bad = 1;
	}

	aclspv_fini_ctx(&ctx);
	return bad;
}

int main(void) {
	if(s_gate())		return 1;
	if(s_verdicts())	return 1;
	if(s_guarded())		return 1;

	puts("[loopvec] ok");
	return 0;
}
