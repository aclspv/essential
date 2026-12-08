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

/** `__builtin_spirv_fwidth` -> core OpFwidth (209) on f32, called WITHOUT
 * a declaration. it is NOT an extinst: the carve emits the plain
 * instruction. a fragment stage is what allows a derivative. */

int main(void);

int main(void) {
	const char*		PATH = __ACLSPV_RSC_DIR "/test/compile/builtin-spirv-fwidth.c";
	aclspv_compile_t	RET;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	acltest_spirv_stats	stats;
	unsigned		N;

	RET = dbg_aclspv_compile_src(PATH, &count, &spirv, 0,
			ACLSPV_CTX_FLAG0_SYMBOL);

	printf("aclspv_compile: %d\n", (int)RET);

	if(RET != ACLSPV_COMPILE_OK || !spirv) {
		fprintf(stderr, "[spirv-fwidth] compile failed: %d\n", (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0 || !stats.m_targets_ok) {
		fputs("[spirv-fwidth] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	N = acltest_spirv_count_op(spirv, count, ACLTEST_SPV_OP_FWIDTH);

	printf("[spirv-fwidth] OpFwidth=%u extinst=%u\n", N, stats.m_num_extinst);

	/** fwidth must NOT be lowered as an extinst. */
	if(N != 1) {
		fprintf(stderr, "[spirv-fwidth] OpFwidth: %u, expected 1\n", N);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[spirv-fwidth] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
