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

/**
 * assigning to a parameter.
 *
 * a parameter is an immutable SSA value, so `x = ...` needs a local variable
 * initialised from the parameter at the entry. covers a straight-line
 * assignment and a branch-local one (the join must resolve the unassigned
 * path to the initial value).
 * */
/** C90 caps a concatenated string literal at 509 characters. */

int main(void);

int main(void) {
	const char*		ARG[] = {__ACLSPV_RSC_DIR "/test/compile/norm-param-assign.1.0.c"};
	aclspv_compile_t	RET;
	aclspv_wrd_t*		spirv = 0;
	acltest_spirv_stats	stats;
	aclspv_wrdcount_t	count = 0;
	unsigned		c_fn;
	unsigned		c_call;

	RET = dbg_aclspv_compile_src(ARG[0], &count
			, &spirv
			, 0
			, 0
			);

	printf("aclspv_compile: %d\n", (int)RET);
	printf("output spirv: %p, %u\n", (void*)spirv, count);

	if(RET != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[param] compile failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	if(!spirv) {
		fputs("[param] compile produced no spir-v\n", stderr);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[param] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	c_fn = acltest_spirv_count_op(spirv, count, (unsigned)SpvOpFunction);
	c_call = acltest_spirv_count_op(spirv, count, (unsigned)SpvOpFunctionCall);

	printf("fn=%u call=%u phi=%u\n", c_fn, c_call, stats.m_num_phi);

	/** bump, cond, and the entry point. */
	if(c_fn != 3) {
		fprintf(stderr, "[param] functions: %u, expected 3\n", c_fn);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(c_call != 2) {
		fprintf(stderr, "[param] calls: %u, expected 2\n", c_call);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[param] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
