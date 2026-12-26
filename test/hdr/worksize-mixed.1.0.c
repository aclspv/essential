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

/** `aclspv-dev/worksize.h` with MIXED operands, at SPIR-V 1.2.
 *
 * one `&` and two `#` in one call: each operand is decided on its own, so the
 * module carries a spec constant for the first and plain constants for the
 * other two, all inside one `OpExecutionModeId ... LocalSizeId`.
 * */
static unsigned s_count_op(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		unsigned		c_op
		) {
	aclspv_wrdcount_t i = 5;
	unsigned n = 0;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return 0;

		if((unsigned)(rd[i] & 0xffff) == c_op)
			++n;

		i += wc;
	}

	return n;
}

int main(void) {
	const char*		ARG[] = {
		__ACLSPV_RSC_DIR "/test/hdr/worksize-mixed.1.0.c",
		ACLTEST_DEV_INC, ACLTEST_BUILD_INC
	};
	/* two -I pairs after the source: 1 + 4 = 5 */
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	aclspv_compile_t	RET;
	acltest_spirv_stats	stats;

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0		= ACLSPV_CTX_FLAG0_SYMBOL;
	usrcfg.m_mdl_mem	= SpvMemoryModelGLSL450;
	usrcfg.m_ver_spv	= aclspv_ver_spv(1, 2);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[hdr-worksize-mixed] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, 0, 0, ARG, 5, 0);

	if(!CTX.m_err)
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);

	printf("aclspv_compile: %d\n", (int)RET);
	printf("output spirv: %p, %u\n", (void*)spirv, count);

	if(RET != ACLSPV_COMPILE_OK || !spirv) {
		fprintf(stderr, "[hdr-worksize-mixed] compile failed: %d\n", (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[hdr-worksize-mixed] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	/** the three operands in ONE LocalSizeId: the execution mode takes IDS,
	 * not literals, when any operand is a spec constant. */
	{
		aclspv_wrdcount_t i = 5;
		int found = 0;

		while(i < count) {
			const unsigned wc = (unsigned)(spirv[i] >> 16);

			if(!wc || i + wc > count)
				break;

			if((unsigned)(spirv[i] & 0xffff)
					== (unsigned)SpvOpExecutionModeId) {
				found = 1;
				break;
			}

			i += wc;
		}

		if(!found) {
			fputs("[hdr-worksize-mixed] no OpExecutionModeId: a mixed call "
					"must use the LocalSizeId form\n", stderr);
			free(spirv);
			return EXIT_FAILURE;
		}
	}

	/** exactly ONE operand became a spec constant; the other two stayed
	 * plain constants. */
	if(s_count_op(spirv, count, (unsigned)SpvOpSpecConstant) != 1) {
		fprintf(stderr
				, "[hdr-worksize-mixed] expected 1 OpSpecConstant, got %u\n"
				, s_count_op(spirv, count, (unsigned)SpvOpSpecConstant));
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[hdr-worksize-mixed] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
