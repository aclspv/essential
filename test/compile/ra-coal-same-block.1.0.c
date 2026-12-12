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

#include <aclspv.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <acltest/srcdir.h>
#include <acltest/compile.h>
#include <acltest/spirv.h>

/**
 * copy coalescing, POSITIVE case: a copy whose residue is a dead STORE.
 *
 * `t = x` and `u = y` copy runtime values. the value flow has already unified
 * each copy — every later read names the SOURCE value directly — so the only
 * trace in the graph is a STORE node carrying the source value into the
 * destination register. with ACLSPV_CTX_FLAG0_RA set, coalescing kills those
 * nodes.
 *
 * the property this test pins down is the one that makes coalescing safe to
 * ship: the killed stores emitted NOTHING, so the module is byte-identical
 * with the pass on and off. the test asserts both halves —
 *
 *   1. flag-off and flag-on produce the same instruction stream (same count,
 *      same OpStore count, same OpLoad count), i.e. the pass is
 *      output-equivalent; and
 *   2. the module is still well formed and validator-clean.
 *
 * a coalescing pass that removed a store which DID emit would change OpStore
 * and fail half 1.
 * */

/** OpLoad / OpStore are not named by acltest/spirv.h's counted set; the
 * numbers come from the SPIR-V headers, not a hand-written table. */
#include <spirv/unified1/spirv.h>

int main(void) {
	const char* ARG[] = {__ACLSPV_RSC_DIR "/test/compile/ra-coal-same-block.1.0.c"};
	aclspv_wrd_t* off = 0;
	aclspv_wrd_t* on = 0;
	aclspv_wrdcount_t n_off = 0;
	aclspv_wrdcount_t n_on = 0;
	aclspv_compile_t ret_off;
	aclspv_compile_t ret_on;
	acltest_spirv_stats stats;
	unsigned store_off, store_on;
	unsigned load_off, load_on;

	/** the same shader, compiled with the RA pass off and then on. */
	ret_off = dbg_aclspv_compile_src(ARG[0], &n_off, &off, 0, 0);
	ret_on = dbg_aclspv_compile_src(ARG[0], &n_on, &on, 0,
			ACLSPV_CTX_FLAG0_RA);

	printf("aclspv_compile off=%d on=%d\n", (int)ret_off, (int)ret_on);

	if(ret_off != ACLSPV_COMPILE_OK || !off
			|| ret_on != ACLSPV_COMPILE_OK || !on) {
		fprintf(stderr, "[ra-coal-same-block] compile failed: off=%d on=%d\n"
				, (int)ret_off, (int)ret_on);
		free(off);
		free(on);
		return EXIT_FAILURE;
	}

	store_off = acltest_spirv_count_op(off, n_off, (unsigned)SpvOpStore);
	store_on  = acltest_spirv_count_op(on,  n_on,  (unsigned)SpvOpStore);
	load_off  = acltest_spirv_count_op(off, n_off, (unsigned)SpvOpLoad);
	load_on   = acltest_spirv_count_op(on,  n_on,  (unsigned)SpvOpLoad);

	printf("off: insts=%u store=%u load=%u\n"
			, (unsigned)n_off, store_off, load_off);
	printf("on : insts=%u store=%u load=%u\n"
			, (unsigned)n_on, store_on, load_on);

	if(acltest_spirv_scan(on, n_on, &stats)) {
		fputs("[ra-coal-same-block] malformed spir-v instruction stream\n"
				, stderr);
		free(off);
		free(on);
		return EXIT_FAILURE;
	}

	/** 1. the pass is output-equivalent: killing the unified stores must not
	 * move a single emitted word. */
	if(n_off != n_on) {
		fprintf(stderr
				, "[ra-coal-same-block] word count moved: off=%u on=%u\n"
				, (unsigned)n_off, (unsigned)n_on);
		free(off);
		free(on);
		return EXIT_FAILURE;
	}

	if(memcmp(off, on, (size_t)n_off * sizeof(aclspv_wrd_t))) {
		fputs("[ra-coal-same-block] module changed under the RA pass\n"
				, stderr);
		free(off);
		free(on);
		return EXIT_FAILURE;
	}

	/** 2. the copies really folded: nothing but the single store to the
	 * output remains. a pass that silently did NOTHING would leave the
	 * copies as extra stores. */
	if(store_on != store_off) {
		fprintf(stderr
				, "[ra-coal-same-block] OpStore changed: off=%u on=%u\n"
				, store_off, store_on);
		free(off);
		free(on);
		return EXIT_FAILURE;
	}

	if(load_on != load_off) {
		fprintf(stderr
				, "[ra-coal-same-block] OpLoad changed: off=%u on=%u\n"
				, load_off, load_on);
		free(off);
		free(on);
		return EXIT_FAILURE;
	}

	if(!stats.m_targets_ok) {
		fputs("[ra-coal-same-block] a branch target names no label\n", stderr);
		free(off);
		free(on);
		return EXIT_FAILURE;
	}

	/** the module this test hands to spirv-val. */
	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[ra-coal-same-block] cannot write %s\n"
					, ACLTEST_OUT);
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
