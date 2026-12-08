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
 *
 * See the LICENSE file for the full text, including LLVM Exceptions.
 */

#include <aclspv.h>
#include <stdio.h>
#include <stdlib.h>

#include <acltest/srcdir.h>
#include <acltest/compile.h>
#include <acltest/spirv.h>

/** `__builtin_spirv_smoothstep` -> GLSL.std.450 SmoothStep (49), called
 * WITHOUT a declaration. clang recognizes the name, so no prototype is
 * needed and the lane matches it by spelling. scalar and vector both map to
 * one instruction over all lanes. */

int main(void);

static int s_run(const char* c_path, const char* c_tag) {
	aclspv_compile_t	RET;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	acltest_spirv_stats	stats;
	unsigned		N;

	RET = dbg_aclspv_compile_src(c_path, &count, &spirv, 0,
			ACLSPV_CTX_FLAG0_SYMBOL);

	printf("%s: aclspv_compile: %d\n", c_tag, (int)RET);

	if(RET != ACLSPV_COMPILE_OK || !spirv) {
		fprintf(stderr, "[%s] compile failed: %d\n", c_tag, (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0 || !stats.m_targets_ok) {
		fprintf(stderr, "[%s] malformed spir-v instruction stream\n", c_tag);
		free(spirv);
		return EXIT_FAILURE;
	}

	N = acltest_spirv_count_extinst(spirv, count, ACLTEST_GLSL_SMOOTHSTEP);

	printf("%s: SmoothStep=%u\n", c_tag, N);

	if(N != 1) {
		fprintf(stderr, "[%s] SmoothStep: %u, expected 1\n", c_tag, N);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[%s] cannot write %s\n", c_tag, ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}

int main(void) {
	if(s_run(__ACLSPV_RSC_DIR "/test/compile/builtin-spirv-smoothstep.c"
				, "smoothstep-scalar"))
		return EXIT_FAILURE;

	if(s_run(__ACLSPV_RSC_DIR "/test/compile/builtin-spirv-smoothstep-vec.c"
				, "smoothstep-vec"))
		return EXIT_FAILURE;

	return EXIT_SUCCESS;
}
