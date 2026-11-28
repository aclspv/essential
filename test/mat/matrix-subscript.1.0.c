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

#include <acltest/onefile.h>
#include <acltest/compile.h>
#include <acltest/spirv.h>

/** a matrix column read is an OpCompositeExtract.
 *
 * a matrix is carried by a struct whose only member is the column array, so
 * the column is reached through that member (`m.m_col[i]`). the member read
 * is the matrix itself, and the subscript on it is an OpCompositeExtract with
 * an immediate index — a matrix is a value with no address, so there is no
 * OpAccessChain.
 * */
/** a matrix column read is an OpCompositeExtract.
 *
 * a matrix is carried by a struct whose only member is the column array, so
 * the column is reached through that member (`m.m_col[i]`). the member read
 * is the matrix itself, and the subscript on it is an OpCompositeExtract with
 * an immediate index — a matrix is a value with no address, so there is no
 * OpAccessChain.
 *
 * the base need not be a named variable: `aclspv_matmul(a, b).m_col[0]` reads
 * a column out of the product value directly.
 * */
static const char* const s_lines[] = {
"typedef float f4 __attribute__((ext_vector_type(4)));\n",
"typedef __attribute__((annotate(\"aclspv_colmgr\")))\n",
"    struct { f4 m_col[4]; } f32x4x4;\n",
"f32x4x4 aclspv_matmul(f32x4x4, f32x4x4) __attribute__((overloadable));\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
"void t(\n",
"    __attribute__((annotate(\"aclspv_storage_class(1)\"))) f4* in,\n",
"    __attribute__((annotate(\"aclspv_storage_class(3)\"))) f4* out\n",
") {\n",
"    f32x4x4 a;\n",
"    f32x4x4 b;\n",
"    f4 c;\n",
"    c = a.m_col[0];\n",
"    c = c + aclspv_matmul(a, b).m_col[1];\n",
"    *out = c;\n",
"}\n",
};
static char s_src[2048];

/** 1 when an OpCompositeExtract exists. */
static int s_has_extract(const aclspv_wrd_t* rd, aclspv_wrdcount_t c) {
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);
		const unsigned op = (unsigned)(rd[i] & 0xffff);

		if(!wc || i + wc > c)
			return 0;

		if(op == (unsigned)SpvOpCompositeExtract)
			return 1;

		i += wc;
	}

	return 0;
}

/** the result id of the first instruction `c_op`, or 0. */
static aclspv_wrd_t s_first_res(const aclspv_wrd_t* rd, aclspv_wrdcount_t c, unsigned c_op) {
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);
		const unsigned op = (unsigned)(rd[i] & 0xffff);

		if(!wc || i + wc > c)
			return 0;

		if(op == c_op)
			return rd[i + 2];

		i += wc;
	}

	return 0;
}

/** 1 when an OpCompositeExtract extracts from `c_base`. */
static int s_extract_from(const aclspv_wrd_t* rd, aclspv_wrdcount_t c, aclspv_wrd_t c_base) {
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);
		const unsigned op = (unsigned)(rd[i] & 0xffff);

		if(!wc || i + wc > c)
			return 0;

		if(op == (unsigned)SpvOpCompositeExtract && wc >= 5 && rd[i + 3] == c_base)
			return 1;

		i += wc;
	}

	return 0;
}

int main(void) {
	struct CXUnsavedFile	files[2];
	const char*		ARG[] = {"main.c"};
	aclspv_compile_t	RET;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	acltest_spirv_stats	stats;

	acltestcfg();
	acltest_concat(s_src, s_lines, (unsigned)(sizeof(s_lines) / sizeof(s_lines[0])));

	files[0].Contents	= s_src;
	files[0].Filename	= "main.c";
	files[0].Length		= (unsigned long)strlen(s_src);

	files[1].Contents	= s_oclbase;
	files[1].Filename	= "opencl-c-base.h";
	files[1].Length		= sizeof(s_oclbase) - 1;

	RET = dbg_aclspv_compile(
			files
			, 2
			, ARG
			, 1
			, &count
			, &spirv
			, 0
			, ACLSPV_CTX_FLAG0_SYMBOL
			);

	printf("aclspv_compile: %d\n", (int)RET);
	printf("output spirv: %p, %u\n", (void*)spirv, count);

	if(RET != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[matrix-subscript] compile failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	if(!spirv) {
		fputs("[matrix-subscript] compile produced no spir-v\n", stderr);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[matrix-subscript] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_has_extract(spirv, count)) {
		fputs("[matrix-subscript] OpCompositeExtract is not emitted\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	/** the column read above the product must extract from the product, not
	 * from one of its operands. */
	{
		const aclspv_wrd_t MATMUL
			= s_first_res(spirv, count, (unsigned)SpvOpMatrixTimesMatrix);

		if(!MATMUL) {
			fputs("[matrix-subscript] the product is not emitted\n", stderr);
			free(spirv);
			return EXIT_FAILURE;
		}

		if(!s_extract_from(spirv, count, MATMUL)) {
			fputs("[matrix-subscript] the column is not extracted from the product\n", stderr);
			free(spirv);
			return EXIT_FAILURE;
		}
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[matrix-subscript] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
