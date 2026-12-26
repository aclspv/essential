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
 * `aclspv-dev/atom.h` through a real shader: every macro is declared with an empty
 * `post`, so each call still lowers from the unsuffixed spelling. the module
 * must carry one instruction per atomic shape and no import for any of them.
 * */

int main(void);

int main(void) {
	const char*		ARG[] = {__ACLSPV_RSC_DIR "/test/hdr/atom.1.0.c"};
	aclspv_compile_t	RET;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	acltest_spirv_stats	stats;

	RET = dbg_aclspv_compile_src(ARG[0], &count
			, &spirv
			, 0
			, ACLSPV_CTX_FLAG0_SYMBOL
			);

	printf("aclspv_compile: %d\n", (int)RET);
	printf("output spirv: %p, %u\n", (void*)spirv, count);

	if(RET != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[hdr-atom] compile failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	if(!spirv) {
		fputs("[hdr-atom] compile produced no spir-v\n", stderr);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[hdr-atom] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	/** every atomic call is lowered in place, so nothing is called. */
	if(acltest_spirv_count_op(spirv, count, ACLTEST_SPV_OP_FUNCTION_CALL) != 0) {
		fputs("[hdr-atom] an atomic was left as a function call\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		static const unsigned OP[] = {
			SpvOpAtomicLoad, SpvOpAtomicStore, SpvOpAtomicExchange,
			SpvOpAtomicCompareExchange, SpvOpAtomicIIncrement,
			SpvOpAtomicIDecrement, SpvOpAtomicIAdd, SpvOpAtomicISub,
			SpvOpAtomicUMin, SpvOpAtomicUMax, SpvOpAtomicAnd,
			SpvOpAtomicOr, SpvOpAtomicXor
		};
		unsigned i;

		for(i = 0; i < sizeof(OP) / sizeof(OP[0]); ++i) {
			if(acltest_spirv_count_op(spirv, count, OP[i]) < 1) {
				fprintf(stderr
						, "[hdr-atom] no instruction with opcode %u\n"
						, OP[i]);
				free(spirv);
				return EXIT_FAILURE;
			}
		}
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[hdr-atom] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
