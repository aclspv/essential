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

/** the image types and their entry-point surface:
 *
 *   typedef annotate("aclspv_img(...)") struct { f32 m[1][1]; } img2d;
 *   typedef annotate("aclspv_sampler") void* sampler;
 *   typedef annotate("aclspv_sampled_img") struct { img2d m; } sampled_img2d;
 *
 * a UniformConstant argument spells the handle DIRECTLY, not a pointer to it.
 * a fixed array of handles is a descriptor array. the carrier structs never
 * become OpTypeStruct, and a descriptor array never carries ArrayStride.
 * */

/** number of OpDecorate instructions carrying `c_decor`. */
static unsigned s_count_decor(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		unsigned		c_decor
		) {
	aclspv_wrdcount_t i = 5;
	unsigned n = 0;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			break;

		if((unsigned)(rd[i] & 0xffff) == (unsigned)SpvOpDecorate
				&& wc >= 3
				&& (unsigned)rd[i + 2] == c_decor)
			++n;

		i += wc;
	}

	return n;
}

int main(void) {
	const char*		ARG[] = {__ACLSPV_RSC_DIR "/test/compile/img-type.1.0.c", ACLTEST_DEV_INC, ACLTEST_BUILD_INC};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	acltest_spirv_stats	stats;
	aclspv_compile_t	RET;

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0 = ACLSPV_CTX_FLAG0_SYMBOL;
	usrcfg.m_mdl_mem = SpvMemoryModelGLSL450;

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[img-type] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, 0, 0, ARG, 5, 0);

	if(!CTX.m_err)
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);

	printf("aclspv_compile: %d\n", (int)RET);
	printf("output spirv: %p, %u\n", (void*)spirv, count);

	if(RET != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[img-type] compile failed: %d\n", (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!spirv) {
		fputs("[img-type] compile produced no spir-v\n", stderr);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[img-type] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		const unsigned c_img = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpTypeImage);
		const unsigned c_smp = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpTypeSampler);
		const unsigned c_si = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpTypeSampledImage);
		const unsigned c_arr = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpTypeArray);
		const unsigned c_struct = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpTypeStruct);
		const unsigned c_var = acltest_spirv_count_var_in(
				spirv, count, (aclspv_wrd_t)SpvStorageClassUniformConstant);
		const unsigned c_stride = s_count_decor(
				spirv, count, (unsigned)SpvDecorationArrayStride);

		printf("img-type: img=%u smp=%u si=%u arr=%u struct=%u var=%u stride=%u\n",
				c_img, c_smp, c_si, c_arr, c_struct, c_var, c_stride);

		if(c_img != 1 || c_smp != 1 || c_si != 1 || c_arr != 1
				|| c_struct != 0 || c_var != 4 || c_stride != 0) {
			fputs("[img-type] the image surface is not the expected shape\n", stderr);
			free(spirv);
			return EXIT_FAILURE;
		}
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[img-type] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
