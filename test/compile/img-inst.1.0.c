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

/** the image instructions:
 *
 *   OpSampledImage / OpImage
 *   OpImageSampleImplicitLod / ExplicitLod
 *   OpImageFetch / Gather
 *   OpImageRead / Write
 *   OpImageQueryLevels / Size
 *
 * the mask is a literal word between the fixed and the optional operands; this
 * case uses None and Lod. a storage image with an Unknown format also demands
 * the two read/write-without-format capabilities.
 * */

static int s_has_capability(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		unsigned		c_cap
		) {
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return 0;

		if((unsigned)(rd[i] & 0xffff) == (unsigned)SpvOpCapability
				&& wc == 2 && rd[i + 1] == (aclspv_wrd_t)c_cap)
			return 1;

		i += wc;
	}

	return 0;
}

int main(void) {
	const char*		ARG[] = {__ACLSPV_RSC_DIR "/test/compile/img-inst.1.0.c", ACLTEST_DEV_INC, ACLTEST_BUILD_INC};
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
		fputs("[img-inst] init failed\n", stderr);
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
		fprintf(stderr, "[img-inst] compile failed: %d\n", (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!spirv) {
		fputs("[img-inst] compile produced no spir-v\n", stderr);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[img-inst] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		const unsigned c_si = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpSampledImage);
		const unsigned c_imp = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpImageSampleImplicitLod);
		const unsigned c_exp = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpImageSampleExplicitLod);
		const unsigned c_fetch = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpImageFetch);
		const unsigned c_gather = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpImageGather);
		const unsigned c_read = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpImageRead);
		const unsigned c_write = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpImageWrite);
		const unsigned c_lv = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpImageQueryLevels);
		const unsigned c_sz = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpImageQuerySize);
		const unsigned c_call = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpFunctionCall);

		printf("img-inst: si=%u imp=%u exp=%u fetch=%u gather=%u read=%u write=%u lv=%u sz=%u call=%u\n",
				c_si, c_imp, c_exp, c_fetch, c_gather
				, c_read, c_write, c_lv, c_sz, c_call);

		if(c_si != 1 || c_imp != 2 || c_exp != 1 || c_fetch != 1
				|| c_gather != 1 || c_read != 1 || c_write != 1
				|| c_lv != 1 || c_sz != 1 || c_call != 0) {
			fputs("[img-inst] the image instructions are not the expected shape\n", stderr);
			free(spirv);
			return EXIT_FAILURE;
		}
	}

	if(!s_has_capability(spirv, count, (unsigned)SpvCapabilityShader)
			|| !s_has_capability(spirv, count, (unsigned)SpvCapabilityImageQuery)
			|| !s_has_capability(spirv, count
				, (unsigned)SpvCapabilityStorageImageReadWithoutFormat)
			|| !s_has_capability(spirv, count
				, (unsigned)SpvCapabilityStorageImageWriteWithoutFormat)) {
		fputs("[img-inst] a required capability is missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[img-inst] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
