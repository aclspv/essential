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
#include <acltest/spirv.h>

/** a COMPOUND assignment to a matrix column at a RUNTIME index.
 *
 * a literal index rebuilds the whole matrix around the new column
 * (`OpCompositeInsert` + store). a runtime one cannot: no instruction inserts
 * at an index that is not immediate, and a matrix is not a scalar to select on.
 * the READ takes the select chain the subscript lane builds, and the STORE-BACK
 * reaches the column through the matrix's own storage — an access chain indexed
 * by the runtime value is a pointer to the column, and the store goes through
 * it, exactly as an array element's would.
 *
 * every compound assignment shares that store-back, so all four float forms are
 * exercised here. `++` | `--` do NOT: they have their own lane, which cannot
 * rebuild a matrix column, and they are refused rather than left unchanged.
 * */

/** the number of instructions with opcode `c_op`. */
static unsigned s_count_op(const aclspv_wrd_t* rd, aclspv_wrdcount_t c, unsigned c_op) {
	aclspv_wrdcount_t	i = 5;
	unsigned		n = 0;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);
		const unsigned op = (unsigned)(rd[i] & 0xffff);

		if(!wc || i + wc > c)
			return n;

		if(op == c_op)
			++n;

		i += wc;
	}

	return n;
}

int main(void) {
	const char*		ARG[] = {__ACLSPV_RSC_DIR "/test/mat/matrix-dyncol-compound.1.0.c", ACLTEST_DEV_INC, ACLTEST_BUILD_INC};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	aclspv_compile_t	RET;
	acltest_spirv_stats	stats;

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0 = ACLSPV_CTX_FLAG0_SYMBOL;

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[matrix-dyncol-compound] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, 0, 0, ARG, 5, 0);

	if(!CTX.m_err) {
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);
	}

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);

	printf("aclspv_compile: %d\n", (int)RET);
	printf("output spirv: %p, %u\n", (void*)spirv, count);

	if(RET != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[matrix-dyncol-compound] compile failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	if(!spirv) {
		fputs("[matrix-dyncol-compound] compile produced no spir-v\n", stderr);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[matrix-dyncol-compound] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	/** two compound assignments: a column add and a column subtract, each
	 * stored back through the matrix's storage. the matrix is behind a buffer
	 * pointer, so the store is real memory and not an SSA value. */
	printf("add %u sub %u mul %u div %u store %u\n"
			, s_count_op(spirv, count, (unsigned)SpvOpFAdd)
			, s_count_op(spirv, count, (unsigned)SpvOpFSub)
			, s_count_op(spirv, count, (unsigned)SpvOpFMul)
			, s_count_op(spirv, count, (unsigned)SpvOpFDiv)
			, s_count_op(spirv, count, (unsigned)SpvOpStore));

	/** every compound assignment shares one store-back, so each of the four
	 * float forms must reach the module. */
	if(!s_count_op(spirv, count, (unsigned)SpvOpFAdd)
			|| !s_count_op(spirv, count, (unsigned)SpvOpFSub)
			|| !s_count_op(spirv, count, (unsigned)SpvOpFMul)
			|| !s_count_op(spirv, count, (unsigned)SpvOpFDiv)) {
		fputs("[matrix-dyncol-compound] the arithmetic is missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(s_count_op(spirv, count, (unsigned)SpvOpStore) < 5) {
		fputs("[matrix-dyncol-compound] the columns are not stored back\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[matrix-dyncol-compound] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
