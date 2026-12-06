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
#include <ae2f/Keys.h>

/**
 * an inlined body carved INTO an inlined body: the nested single-iteration
 * loop scaffolds of the inliner.
 *
 * every call here is `inline` with ACLSPV_CTX_FLAG0_INLINE_BY_DEFAULT on, so
 * `clamp_both` is carved at both of its call sites and, in turn, carves
 * `clamp_lo` twice inside each of them. three scaffolds deep, the registers
 * of one scaffold must never be served as the value of another's block: the
 * module used to come out with an OpPhi naming a value defined in a loop that
 * does not dominate the phi's block, which spirv-val rejects.
 *
 * the shape is small on purpose: only the nesting matters.
 * */

int main(void) {
	const char* ARG[] = {__ACLSPV_RSC_DIR "/test/compile/inline-nest.1.0.c"};
	aclspv_compile_t RET;
	aclspv_wrd_t* spirv = 0;
	aclspv_wrdcount_t count = 0;
	unsigned calls;
	acltest_spirv_stats stats;

	RET = dbg_aclspv_compile_src(ARG[0], &count, &spirv, 0,
			ACLSPV_CTX_FLAG0_INLINE_BY_DEFAULT);

	printf("aclspv_compile: %d\n", (int)RET);
	printf("output spirv: %p, %u\n", (void*)spirv, count);

	if(RET != ACLSPV_COMPILE_OK || !spirv) {
		fprintf(stderr, "[inline-nest] compile failed: %d\n", (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats)) {
		fputs("[inline-nest] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	calls = acltest_spirv_count_op(spirv, count,
			(unsigned)ACLTEST_SPV_OP_FUNCTION_CALL);

	/** every callee here is `inline` and the flag carves them: nothing is
	 * left as an OpFunctionCall. */
	if(calls != 0) {
		fprintf(stderr, "[inline-nest] unexpected OpFunctionCall count: %u\n"
				, calls);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[inline-nest] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
