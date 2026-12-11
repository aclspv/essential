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

/** fp6 literal casts.
 *
 * a 6-bit literal is carried as its pattern. the float and the integer
 * sources must both fold to the OCP MX bit patterns:
 *   E2M3 0.5 = 0x04, 1.0 = 0x08, 3 = 0x14, 7.5 = 0x1F, -1.0 = 0x28
 *   E3M2 0.5 = 0x08, 1.0 = 0x0C, 3 = 0x12, 28 = 0x1F, -1.0 = 0x2C
 * */

enum {
	OP_TYPE_FLOAT	= 22,
	OP_CONSTANT	= 43
};

/** id of the 6-bit OpTypeFloat with encoding `c_encoding`, or 0. */
static aclspv_wrd_t s_f6_type(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		aclspv_wrd_t		c_encoding
		) {
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);
		const unsigned op = (unsigned)(rd[i] & 0xffff);

		if(!wc || i + wc > c)
			return 0;

		if(op == (unsigned)OP_TYPE_FLOAT
				&& wc >= 4
				&& rd[i + 2] == 6
				&& rd[i + 3] == c_encoding)
			return rd[i + 1];

		i += wc;
	}

	return 0;
}

/** 1 when an OpConstant of type `c_ty` carries `c_bits` in its low six bits. */
static int s_has_const(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		aclspv_wrd_t		c_ty,
		aclspv_wrd_t		c_bits
		) {
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);
		const unsigned op = (unsigned)(rd[i] & 0xffff);

		if(!wc || i + wc > c)
			return 0;

		if(op == (unsigned)OP_CONSTANT
				&& wc >= 4
				&& rd[i + 1] == c_ty
				&& (rd[i + 3] & 0x3Fu) == c_bits)
			return 1;

		i += wc;
	}

	return 0;
}

int main(void);

int main(void) {
	const char*		ARG[] = {__ACLSPV_RSC_DIR "/test/comp-fp6/fp6-literal.1.0.c"};
	aclspv_compile_t	RET;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	acltest_spirv_stats	stats;
	aclspv_wrd_t		TYA;
	aclspv_wrd_t		TYB;

	RET = dbg_aclspv_compile_src(ARG[0], &count
			, &spirv
			, 0 
			, ACLSPV_CTX_FLAG0_SYMBOL
			);

	printf("aclspv_compile: %d\n", (int)RET);
	printf("output spirv: %p, %u\n", (void*)spirv, count);

	if(RET != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[fp6-literal] compile failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	if(!spirv) {
		fputs("[fp6-literal] compile produced no spir-v\n", stderr);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[fp6-literal] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	TYA = s_f6_type(spirv, count, (aclspv_wrd_t)SpvFPEncodingFloat6E2M3EXT);
	TYB = s_f6_type(spirv, count, (aclspv_wrd_t)SpvFPEncodingFloat6E3M2EXT);

	if(!TYA || !TYB) {
		fputs("[fp6-literal] missing fp6 type(s)\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_has_const(spirv, count, TYA, 0x04u)) {
		fputs("[fp6-literal] (f6a)0.5f constant is wrong\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_has_const(spirv, count, TYA, 0x08u)) {
		fputs("[fp6-literal] (f6a)1.0f constant is wrong\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_has_const(spirv, count, TYA, 0x14u)) {
		fputs("[fp6-literal] (f6a)3 constant is wrong\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_has_const(spirv, count, TYA, 0x1Fu)) {
		fputs("[fp6-literal] (f6a)7.5f constant is wrong\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_has_const(spirv, count, TYA, 0x28u)) {
		fputs("[fp6-literal] (f6a)-1.0f constant is wrong\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_has_const(spirv, count, TYB, 0x08u)) {
		fputs("[fp6-literal] (f6b)0.5f constant is wrong\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_has_const(spirv, count, TYB, 0x0Cu)) {
		fputs("[fp6-literal] (f6b)1.0f constant is wrong\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_has_const(spirv, count, TYB, 0x12u)) {
		fputs("[fp6-literal] (f6b)3 constant is wrong\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_has_const(spirv, count, TYB, 0x1Fu)) {
		fputs("[fp6-literal] (f6b)28.0f constant is wrong\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_has_const(spirv, count, TYB, 0x2Cu)) {
		fputs("[fp6-literal] (f6b)-1.0f constant is wrong\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[fp6-literal] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
