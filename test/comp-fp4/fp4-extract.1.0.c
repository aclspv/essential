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

/** reading an fp4 E2M1 field out of a packed word.
 *
 * four bits are narrower than any scalar c can hold on its own, so the field is
 * read with OpBitcastExtractEXT — the result type of that call is the 4-bit
 * OpTypeFloat with the Float4E2M1EXT encoding. the module must carry the
 * BitcastExtractEXT and Float4EXT capabilities and the
 * SPV_EXT_ocp_microscaling_types extension, and the read must be an extract,
 * not a bitcast.
 * */

enum {
	OP_EXTENSION	= 10,
	OP_TYPE_FLOAT	= 22
};

/** 1 when the module declares `c_ext`. */
static int s_has_extension(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		const char*		c_ext
		) {
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);
		const unsigned op = (unsigned)(rd[i] & 0xffff);

		if(!wc || i + wc > c)
			return 0;

		if(op == (unsigned)OP_EXTENSION) {
			const char* const STR = (const char*)&rd[i + 1];
			const aclspv_wrdcount_t MAX = (wc - 1u) * 4u;
			aclspv_wrdcount_t j = 0;

			while(j < MAX && c_ext[j] && STR[j] == c_ext[j])
				++j;

			if(j < MAX && !c_ext[j] && !STR[j])
				return 1;
		}

		i += wc;
	}

	return 0;
}

/** 1 when a 4-bit OpTypeFloat has the requested FP encoding. */
static int s_has_f4_type(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		aclspv_wrd_t		c_encoding,
		aclspv_wrd_t*		r_ty
		) {
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);
		const unsigned op = (unsigned)(rd[i] & 0xffff);

		if(!wc || i + wc > c)
			return 0;

		if(op == (unsigned)OP_TYPE_FLOAT
				&& wc >= 4
				&& rd[i + 2] == 4
				&& rd[i + 3] == c_encoding) {
			if(r_ty) *r_ty = rd[i + 1];
			return 1;
		}

		i += wc;
	}

	return 0;
}

int main(void);

int main(void) {
	const char*		ARG[] = {__ACLSPV_RSC_DIR "/test/comp-fp4/fp4-extract.1.0.c"};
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
		fprintf(stderr, "[fp4-extract] compile failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	if(!spirv) {
		fputs("[fp4-extract] compile produced no spir-v\n", stderr);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[fp4-extract] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_has_f4_type(spirv, count, (aclspv_wrd_t)SpvFPEncodingFloat4E2M1EXT, 0)) {
		fputs("[fp4-extract] no 4-bit OpTypeFloat with Float4E2M1EXT encoding\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_has_extension(spirv, count, "SPV_EXT_ocp_microscaling_types")) {
		fputs("[fp4-extract] SPV_EXT_ocp_microscaling_types extension is not declared\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!acltest_spirv_has_capability(spirv, count, (unsigned)SpvCapabilityFloat4EXT)) {
		fputs("[fp4-extract] Float4EXT capability is not declared\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!acltest_spirv_has_capability(spirv, count, (unsigned)SpvCapabilityBitcastExtractEXT)) {
		fputs("[fp4-extract] BitcastExtractEXT capability is not declared\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_count_op(spirv, count, (unsigned)SpvOpBitcastExtractEXT) != 1) {
		fputs("[fp4-extract] the fp4 field was not read with one OpBitcastExtractEXT\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_count_op(spirv, count, (unsigned)SpvOpBitcast)) {
		fputs("[fp4-extract] the fp4 field was read with an OpBitcast\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!acltest_spirv_count_op(spirv, count, (unsigned)SpvOpFConvert)) {
		fputs("[fp4-extract] E2M1 -> float conversion is not an OpFConvert\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[fp4-extract] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
