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

#include <aclspv.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <acltest/srcdir.h>
#include <acltest/compile.h>
#include <acltest/spirv.h>

/** force-fma: merges `a * b + c` into ONE OpFMA.
 *
 * the property this test pins down:
 *
 *   1. flag OFF and flag ON produce DIFFERENT instruction streams: the merge
 *      only happens when asked (ACLSPV_CTX_FLAG0_RA_FORCEFMA);
 *   2. with the flag ON the module has an OpFMA (137) and the merged pair is
 *      gone — the ON module lost exactly one OpFMul;
 *   3. the module is still well formed and validator-clean.
 * */

#define	S_OP_LOAD	61
#define	S_OP_STORE	62
#define	S_OP_FADD	129
#define	S_OP_FMUL	133
#define	S_OP_FMA	4427

/** compile the shader with cfg.m_flag0 = c_flag0 and dump the words. */
static aclspv_compile_t s_build(
		aclspv_wrd_t			c_flag0,
		aclspv_wrdcount_t* ae2f_restrict	wr_count,
		aclspv_wrd_t* ae2f_restrict* ae2f_restrict	wr_spirv) {
	const char*	ARG[] = {
		__ACLSPV_RSC_DIR "/test/compile/ra-fma.1.0.c"
		, "-I", __ACLSPV_RSC_DIR "/inc"
		, "-I", __ACLSPV_BUILD_DIR "/3rdinc"
	};
	x_aclspv_ctx	ctx;
	aclspv_usrcfg_t	cfg;
	aclspv_compile_t e;
	aclspv_wrdcount_t count = 0;
	aclspv_wrd_t* spirv = 0;

	memset(&cfg, 0, sizeof(cfg));
	cfg.m_flag0		= c_flag0;
	cfg.m_mdl_mem		= SpvMemoryModelVulkan;
	cfg.m_ver_spv		= aclspv_ver_spv(1, 6);

	if(aclspv_init_ctx(&ctx, &cfg))
		return ACLSPV_COMPILE_UNHANDLED;

	e = aclspv_ctx_build3(&ctx, 0, 0, ARG, 5, 0);

	if(!e)
		e = aclspv_dump_ctx_output(&ctx, &count, &spirv);

	aclspv_fini_ctx(&ctx);

	*wr_count = count;
	*wr_spirv = spirv;
	return e;
}

int main(void) {
	aclspv_wrd_t* off = 0;
	aclspv_wrd_t* on = 0;
	aclspv_wrdcount_t n_off = 0;
	aclspv_wrdcount_t n_on = 0;
	aclspv_compile_t ret_off;
	aclspv_compile_t ret_on;
	acltest_spirv_stats stats;
	unsigned fma_off, fma_on;
	unsigned mul_off, mul_on;
	unsigned add_off, add_on;

	/** the same shader, compiled with the FMA pass off and then on. */
	ret_off = s_build(0, &n_off, &off);
	ret_on = s_build(ACLSPV_CTX_FLAG0_RA_FORCEFMA, &n_on, &on);

	printf("aclspv_compile off=%d on=%d\n", (int)ret_off, (int)ret_on);

	if(ret_off != ACLSPV_COMPILE_OK || !off
			|| ret_on != ACLSPV_COMPILE_OK || !on) {
		fprintf(stderr, "[ra-fma] compile failed: off=%d on=%d\n"
				, (int)ret_off, (int)ret_on);
		free(off);
		free(on);
		return EXIT_FAILURE;
	}

	fma_off = acltest_spirv_count_op(off, n_off, S_OP_FMA);
	fma_on  = acltest_spirv_count_op(on,  n_on,  S_OP_FMA);
	mul_off = acltest_spirv_count_op(off, n_off, S_OP_FMUL);
	mul_on  = acltest_spirv_count_op(on,  n_on,  S_OP_FMUL);
	add_off = acltest_spirv_count_op(off, n_off, S_OP_FADD);
	add_on  = acltest_spirv_count_op(on,  n_on,  S_OP_FADD);

	printf("off: insts=%u fma=%u fmul=%u fadd=%u\n"
			, (unsigned)n_off, fma_off, mul_off, add_off);
	printf("on : insts=%u fma=%u fmul=%u fadd=%u\n"
			, (unsigned)n_on, fma_on, mul_on, add_on);

	if(acltest_spirv_scan(on, n_on, &stats)) {
		fputs("[ra-fma] malformed spir-v instruction stream\n", stderr);
		free(off);
		free(on);
		return EXIT_FAILURE;
	}

	/** 1. the merge only happens with the flag set: the OFF module has no
	 * OpFMA and the ON one does. */
	if(fma_off || !fma_on) {
		fprintf(stderr, "[ra-fma] OpFMA off=%u on=%u, want 0 then >0\n"
				, fma_off, fma_on);
		free(off);
		free(on);
		return EXIT_FAILURE;
	}

	/** 2. the merged pair is gone: the ON module lost one OpFMul AND one
	 * OpFAdd (the add became the OpFMA). */
	if(mul_on != mul_off - 1u || add_on != add_off - 1u) {
		fprintf(stderr, "[ra-fma] pair not merged: fmul %u->%u fadd %u->%u\n"
				, mul_off, mul_on, add_off, add_on);
		free(off);
		free(on);
		return EXIT_FAILURE;
	}

	if(fma_off != 0u || fma_on != 1u) {
		fprintf(stderr, "[ra-fma] OpFMA off=%u on=%u, want 0 then 1\n"
				, fma_off, fma_on);
		free(off);
		free(on);
		return EXIT_FAILURE;
	}

	if(!stats.m_targets_ok) {
		fputs("[ra-fma] a branch target names no label\n", stderr);
		free(off);
		free(on);
		return EXIT_FAILURE;
	}

	/** the module this test hands to spirv-val. */
	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[ra-fma] cannot write %s\n", ACLTEST_OUT);
			free(off);
			free(on);
			return EXIT_FAILURE;
		}

		fwrite(on, sizeof(aclspv_wrd_t), (size_t)n_on, fp);
		fclose(fp);
	}

	free(off);
	free(on);
	return EXIT_SUCCESS;
}
