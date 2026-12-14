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
 * the tessellation stages.
 *
 * `_TessellationControl` and `_TessellationEvaluation` each select their
 * execution model, and the stage rules add what spir-v demands:
 *  - the `Tessellation` capability
 *  - the control stage's OutputVertices(26, 3) patch size, and its LocalSize
 *  - the evaluation stage's Quads(24) and SpacingFractionalOdd(3)
 *  - the built-in `_InvocationId`(8), `_PatchVertices`(14), `_TessCoord`(13)
 *
 * note: the test targets are compiled with -DNDEBUG, so assert() is a
 * no-op here. every check must be an explicit branch returning failure.
 * */

/** how many OpExecutionMode instructions the module carries. */
static unsigned s_count_execmode(const aclspv_wrd_t* rd, aclspv_wrdcount_t c) {
	aclspv_wrdcount_t i = 5;
	unsigned n = 0;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			break;

		if((unsigned)(rd[i] & 0xFFFFu) == (unsigned)SpvOpExecutionMode)
			++n;

		i += wc;
	}

	return n;
}

/** how many `BuiltIn <bltin>` decorations the module carries. */
static unsigned s_count_bltin(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		unsigned		c_bltin
		) {
	aclspv_wrdcount_t i = 5;
	unsigned n = 0;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			break;

		if((unsigned)(rd[i] & 0xFFFFu) == (unsigned)SpvOpDecorate
				&& wc >= 4
				&& (unsigned)(rd[i + 2] & 0xFFFFu)
					== (unsigned)SpvDecorationBuiltIn
				&& (unsigned)(rd[i + 3] & 0xFFFFu) == c_bltin)
			++n;

		i += wc;
	}

	return n;
}

int main(void);

int main(void) {
	const char*		ARG[] = {__ACLSPV_RSC_DIR "/test/compile/geom-stage-tess.1.0.c"};
	aclspv_compile_t	RET;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	acltest_spirv_stats	stats;
	unsigned		num_execmode;

	RET = dbg_aclspv_compile_src(ARG[0], &count
			, &spirv
			, 0
			, ACLSPV_CTX_FLAG0_SYMBOL
			);

	printf("aclspv_compile: %d\n", (int)RET);
	printf("output spirv: %p, %u\n", (void*)spirv, count);

	if(RET != ACLSPV_COMPILE_OK || !spirv) {
		fprintf(stderr, "[geom-stage-tess.1.0] compile failed: %d\n", (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[geom-stage-tess.1.0] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!acltest_spirv_has_capability(spirv, count, SpvCapabilityTessellation)) {
		fputs("[geom-stage-tess.1.0] the Tessellation capability is missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	/** OutputVertices(26), LocalSize(17), Quads(24), SpacingFractionalOdd(3). */
	num_execmode = s_count_execmode(spirv, count);

	printf("execmode=%u\n", num_execmode);

	if(num_execmode != 4) {
		fprintf(stderr, "[geom-stage-tess.1.0] execution modes: %u, expected 4\n"
				, num_execmode);
		free(spirv);
		return EXIT_FAILURE;
	}

	/** InvocationId(8), PatchVertices(14), TessCoord(13). */
	{
		const unsigned n_iid	= s_count_bltin(spirv, count, 8);
		const unsigned n_pv	= s_count_bltin(spirv, count, 14);
		const unsigned n_tc	= s_count_bltin(spirv, count, 13);

		printf("invocationid=%u patchvertices=%u tesscoord=%u\n"
				, n_iid, n_pv, n_tc);

		if(n_iid != 1 || n_pv != 1 || n_tc != 1) {
			fputs("[geom-stage-tess.1.0] a tessellation built-in is missing\n", stderr);
			free(spirv);
			return EXIT_FAILURE;
		}
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[geom-stage-tess.1.0] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
