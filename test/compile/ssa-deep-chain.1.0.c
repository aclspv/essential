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

#include <acltest/srcdir.h>
#include <acltest/compile.h>
#include <acltest/spirv.h>

/** a long straight chain of selections must still resolve its carried value
 * through the value-flow graph. the visited-chain capacity is not the
 * predecessor capacity: this chain is 100 merges deep. a failure shows up as
 * a memory seed load of the accumulator, so the module has more than the one
 * input load. */

/** OpLoad. acltest/spirv.h does not name it. */
#define	S_OP_LOAD	61

int main(void);

int main(void) {
	const char* ARG[] = {__ACLSPV_RSC_DIR "/test/compile/ssa-deep-chain.1.0.c"};
	aclspv_compile_t RET;
	aclspv_wrd_t* spirv = 0;
	aclspv_wrdcount_t count = 0;
	unsigned loads;
	acltest_spirv_stats stats;

	RET = dbg_aclspv_compile_src(ARG[0], &count, &spirv, 0, 0);

	printf("aclspv_compile: %d\n", (int)RET);
	printf("output spirv: %p, %u\n", (void*)spirv, count);

	if(RET != ACLSPV_COMPILE_OK || !spirv) {
		fprintf(stderr, "[ssa-deep-chain] compile failed: %d\n", (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats)) {
		fputs("[ssa-deep-chain] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	loads = acltest_spirv_count_op(spirv, count, (unsigned)S_OP_LOAD);

	printf("loads=%u phi=%u selmerge=%u\n"
			, loads, stats.m_num_phi, stats.m_num_selmerge);

	/** exactly one: the input read. a second load is the accumulator read
	 * from its (never stored) memory seed. */
	if(loads != 1) {
		fprintf(stderr, "[ssa-deep-chain] expected 1 OpLoad, got %u\n", loads);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(stats.m_num_selmerge < 100 || !stats.m_targets_ok) {
		fputs("[ssa-deep-chain] selection chain incomplete\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[ssa-deep-chain] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
