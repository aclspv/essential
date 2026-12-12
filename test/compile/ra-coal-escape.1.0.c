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

#include <spirv/unified1/spirv.h>

/**
 * copy coalescing, NEGATIVE case: the address escapes, so the copy is pinned.
 *
 * `t` has its address taken through `&t`, and is read and written through the
 * pointer. its storage is therefore observable outside the SSA scope, and a
 * copy into it cannot be killed — an aggressive coalescer that ignored the
 * escape would delete the OpVariable that the OpLoad/OpStore still name.
 *
 * the test asserts the guard held:
 *
 *   1. the module still carries the Function-storage OpVariable,
 *   2. it still carries both reads and the write through the pointer, and
 *   3. the module is byte-identical with the RA pass on and off — the pass
 *      refused everything it could not prove, so nothing moved.
 * */

int main(void) {
	const char* ARG[] = {__ACLSPV_RSC_DIR "/test/compile/ra-coal-escape.1.0.c"};
	aclspv_wrd_t* off = 0;
	aclspv_wrd_t* on = 0;
	aclspv_wrdcount_t n_off = 0;
	aclspv_wrdcount_t n_on = 0;
	aclspv_compile_t ret_off;
	aclspv_compile_t ret_on;
	acltest_spirv_stats stats;
	unsigned var_on, load_on, store_on;

	ret_off = dbg_aclspv_compile_src(ARG[0], &n_off, &off, 0, 0);
	ret_on = dbg_aclspv_compile_src(ARG[0], &n_on, &on, 0,
			ACLSPV_CTX_FLAG0_RA);

	printf("aclspv_compile off=%d on=%d\n", (int)ret_off, (int)ret_on);

	if(ret_off != ACLSPV_COMPILE_OK || !off
			|| ret_on != ACLSPV_COMPILE_OK || !on) {
		fprintf(stderr, "[ra-coal-escape] compile failed: off=%d on=%d\n"
				, (int)ret_off, (int)ret_on);
		free(off);
		free(on);
		return EXIT_FAILURE;
	}

	var_on   = acltest_spirv_count_op(on, n_on, (unsigned)SpvOpVariable);
	load_on  = acltest_spirv_count_op(on, n_on, (unsigned)SpvOpLoad);
	store_on = acltest_spirv_count_op(on, n_on, (unsigned)SpvOpStore);

	printf("on: insts=%u var=%u load=%u store=%u\n"
			, (unsigned)n_on, var_on, load_on, store_on);

	if(acltest_spirv_scan(on, n_on, &stats)) {
		fputs("[ra-coal-escape] malformed spir-v instruction stream\n", stderr);
		free(off);
		free(on);
		return EXIT_FAILURE;
	}

	/** 1. the escaped variable keeps its storage. the shader declares one
	 * Function-storage local; the interface variables live in Input/Output. */
	if(!var_on) {
		fputs("[ra-coal-escape] the escaped OpVariable was removed\n", stderr);
		free(off);
		free(on);
		return EXIT_FAILURE;
	}

	/** 2. the reads and the write through the pointer survive: two loads of
	 * `t` and one store through it, plus the output store. */
	if(load_on < 2) {
		fprintf(stderr
				, "[ra-coal-escape] expected >=2 OpLoad through the pointer, got %u\n"
				, load_on);
		free(off);
		free(on);
		return EXIT_FAILURE;
	}

	if(store_on < 2) {
		fprintf(stderr
				, "[ra-coal-escape] expected >=2 OpStore (seed + pointer write), got %u\n"
				, store_on);
		free(off);
		free(on);
		return EXIT_FAILURE;
	}

	/** 3. the guard refused everything it could not prove. */
	if(n_off != n_on
			|| memcmp(off, on, (size_t)n_off * sizeof(aclspv_wrd_t))) {
		fputs("[ra-coal-escape] the pass changed a refused module\n", stderr);
		free(off);
		free(on);
		return EXIT_FAILURE;
	}

	if(!stats.m_targets_ok) {
		fputs("[ra-coal-escape] a branch target names no label\n", stderr);
		free(off);
		free(on);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[ra-coal-escape] cannot write %s\n", ACLTEST_OUT);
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
