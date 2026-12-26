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
 * `aclspv-dev/decor.h` through a real shader.
 *
 * each reserved name must reach the module as the decoration it names:
 * `_Location0`, `_Location1`, `_Position`, `_VertexIndex`, `_Flat` and
 * `_NoPerspective`.
 * */

/** true when a `OpDecorate <target> <decoration>` instruction is present. */
static int s_decor(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		unsigned		c_decor,
		int			c_needs_target
		) {
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return 0;

		if((unsigned)(rd[i] & 0xffff) == (unsigned)SpvOpDecorate
				&& wc >= 3
				&& (unsigned)rd[i + 2] == c_decor) {
			if(!c_needs_target || (unsigned)(rd[i + 3]) != 0xFFFFFFFFu)
				return 1;
		}

		i += wc;
	}

	return 0;
}

/** true when `OpDecorate <target> <decoration> <value>` carries `c_value`. */
static int s_decor_val(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		unsigned		c_decor,
		unsigned		c_value
		) {
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return 0;

		if((unsigned)(rd[i] & 0xffff) == (unsigned)SpvOpDecorate
				&& wc >= 4
				&& (unsigned)rd[i + 2] == c_decor
				&& (unsigned)rd[i + 3] == c_value)
			return 1;

		i += wc;
	}

	return 0;
}

int main(void);

int main(void) {
	const char*		ARG[] = {__ACLSPV_RSC_DIR "/test/hdr/decor.1.0.c"};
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
		fprintf(stderr, "[hdr-decor] compile failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	if(!spirv) {
		fputs("[hdr-decor] compile produced no spir-v\n", stderr);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[hdr-decor] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	/** `_VertexIndex` and `_Position` are built-ins; the two locations are
	 * `_Location0` and `_Location1`. */
	if(!s_decor_val(spirv, count, (unsigned)SpvDecorationBuiltIn,
				(unsigned)SpvBuiltInVertexIndex)
			|| !s_decor_val(spirv, count, (unsigned)SpvDecorationBuiltIn,
				(unsigned)SpvBuiltInPosition)) {
		fputs("[hdr-decor] a built-in decoration is missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_decor_val(spirv, count, (unsigned)SpvDecorationLocation, 0u)
			|| !s_decor_val(spirv, count, (unsigned)SpvDecorationLocation, 1u)) {
		fputs("[hdr-decor] a location decoration is missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_decor(spirv, count, (unsigned)SpvDecorationFlat, 0)
			|| !s_decor(spirv, count, (unsigned)SpvDecorationNoPerspective, 0)) {
		fputs("[hdr-decor] an interpolation decoration is missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[hdr-decor] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
