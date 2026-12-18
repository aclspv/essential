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

/**
 * copy coalescing, POSITIVE case: a copy whose residue is a dead STORE.
 *
 * `t = x` and `u = y` copy runtime values. the value flow has already unified
 * each copy — every later read names the SOURCE value directly — so the only
 * trace in the graph is a STORE node carrying the source value into the
 * destination register. the register-allocation analysis (and so the coalescing
 * pass) always runs, and coalescing kills those nodes.
 *
 * the property this test pins down is the one that makes coalescing safe to
 * ship: the killed stores emitted NOTHING, so the module carries only the
 * input load and the output store the source wrote — no extra store per copy,
 * and the module is well formed and validator-clean.
 *
 * a coalescing pass that removed a store which DID emit would change the
 * OpStore count.
 * */

/** OpLoad / OpStore are not named by acltest/spirv.h's counted set; the
 * numbers come from the SPIR-V headers, not a hand-written table. */
#include <spirv/unified1/spirv.h>

int main(void) {
	const char* ARG[] = {__ACLSPV_RSC_DIR "/test/compile/ra-coal-same-block.1.0.c"};
	aclspv_wrd_t* on = 0;
	aclspv_wrdcount_t n_on = 0;
	aclspv_compile_t ret_on;
	acltest_spirv_stats stats;
	unsigned store_on;
	unsigned load_on;

	ret_on = dbg_aclspv_compile_src(ARG[0], &n_on, &on, 0, 0);

	printf("aclspv_compile on=%d\n", (int)ret_on);

	if(ret_on != ACLSPV_COMPILE_OK || !on) {
		fprintf(stderr, "[ra-coal-same-block] compile failed: on=%d\n"
				, (int)ret_on);
		free(on);
		return EXIT_FAILURE;
	}

	store_on  = acltest_spirv_count_op(on,  n_on,  (unsigned)SpvOpStore);
	load_on   = acltest_spirv_count_op(on,  n_on,  (unsigned)SpvOpLoad);

	printf("on : insts=%u store=%u load=%u\n"
			, (unsigned)n_on, store_on, load_on);

	if(acltest_spirv_scan(on, n_on, &stats)) {
		fputs("[ra-coal-same-block] malformed spir-v instruction stream\n"
				, stderr);
		free(on);
		return EXIT_FAILURE;
	}

	/** the copies folded: one load of the input, one store to the output.
	 * a pass that silently did NOTHING would leave the copies as extra
	 * stores. */
	if(store_on != 1) {
		fprintf(stderr
				, "[ra-coal-same-block] OpStore count: %u, expected 1\n"
				, store_on);
		free(on);
		return EXIT_FAILURE;
	}

	if(load_on != 1) {
		fprintf(stderr
				, "[ra-coal-same-block] OpLoad count: %u, expected 1\n"
				, load_on);
		free(on);
		return EXIT_FAILURE;
	}

	if(!stats.m_targets_ok) {
		fputs("[ra-coal-same-block] a branch target names no label\n", stderr);
		free(on);
		return EXIT_FAILURE;
	}

	/** the module this test hands to spirv-val. */
	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[ra-coal-same-block] cannot write %s\n"
					, ACLTEST_OUT);
			free(on);
			return EXIT_FAILURE;
		}

		fwrite(on, sizeof(aclspv_wrd_t), (size_t)n_on, fp);
		fclose(fp);
	}

	free(on);
	return EXIT_SUCCESS;
}
