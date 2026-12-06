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

/** `__builtin_floorf` -> GLSL.std.450 Floor on f32. */

/** `__builtin_elementwise_floor` -> GLSL.std.450 Floor on a vector. */

int main(void);

static int s_run(const char* c_path, const char* c_tag) {
	aclspv_compile_t	RET;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	acltest_spirv_stats	stats;

	RET = dbg_aclspv_compile_src(c_path, &count, &spirv, 0,
			ACLSPV_CTX_FLAG0_SYMBOL);

	printf("%s: aclspv_compile: %d\n", c_tag, (int)RET);

	if(RET != ACLSPV_COMPILE_OK || !spirv) {
		fprintf(stderr, "[%s] compile failed: %d\n", c_tag, (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fprintf(stderr, "[%s] malformed spir-v instruction stream\n", c_tag);
		free(spirv);
		return EXIT_FAILURE;
	}

	printf("%s: extinst=%u floor=%u targets_ok=%d\n"
			, c_tag, stats.m_num_extinst, stats.m_num_floor, stats.m_targets_ok);

	if(stats.m_num_floor < 1 || !stats.m_targets_ok) {
		fprintf(stderr, "[%s] Floor was not emitted\n", c_tag);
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
	if(s_run(__ACLSPV_RSC_DIR "/test/compile/builtin-floorf.c", "floorf")) return EXIT_FAILURE;
	if(s_run(__ACLSPV_RSC_DIR "/test/compile/builtin-floor-vec.c", "elementwise_floor")) return EXIT_FAILURE;
	return EXIT_SUCCESS;
}
