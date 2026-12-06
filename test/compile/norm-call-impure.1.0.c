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
 * an impure call invalidates the tracked register values.
 *
 * setv writes through its pointer parameter, so the module cannot own what
 * it touches: the read of *in after the call must be a fresh OpLoad, not the
 * value cached before it. a pure callee would leave the cache intact.
 * */
/** C90 caps a concatenated string literal at 509 characters. */

int main(void);

int main(void) {
	const char*		ARG[] = {__ACLSPV_RSC_DIR "/test/compile/norm-call-impure.1.0.c"};
	aclspv_compile_t	RET;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	acltest_spirv_stats	stats;
	unsigned		c_call;
	unsigned		c_load;

	RET = dbg_aclspv_compile_src(ARG[0], &count
			, &spirv
			, 0
			, 0
			);

	printf("aclspv_compile: %d\n", (int)RET);
	printf("output spirv: %p, %u\n", (void*)spirv, count);

	if(RET != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[norm-call-impure] compile failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	if(!spirv) {
		fputs("[norm-call-impure] compile produced no spir-v\n", stderr);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[norm-call-impure] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	c_call = acltest_spirv_count_op(spirv, count, (unsigned)SpvOpFunctionCall);
	c_load = acltest_spirv_count_op(spirv, count, (unsigned)SpvOpLoad);

	printf("call=%u load=%u\n", c_call, c_load);

	if(c_call != 2) {
		fprintf(stderr, "[norm-call-impure] calls: %u, expected 2\n", c_call);
		free(spirv);
		return EXIT_FAILURE;
	}

	/** t_impure: one load for the pre-call read, one for the post-call read
	 * (`in` is read again, so the clobbered reload is referred).
	 *
	 * t_dead: one load for the pre-call read only. the clobber materialises a
	 * reload for `in` there too, but nothing reads it afterwards, so aclcur
	 * drops it — a clobber load is not an instruction until it is referred.
	 */
	if(c_load != 3) {
		fprintf(stderr, "[norm-call-impure] loads: %u, expected 3\n"
				, c_load);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[norm-call-impure] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
