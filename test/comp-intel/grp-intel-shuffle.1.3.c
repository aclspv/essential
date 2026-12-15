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
 * See the License for the full text, including LLVM Exceptions.
 */

#include <aclspv.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <acltest/srcdir.h>
#include <acltest/spirv.h>

/** the INTEL vendor subgroup shuffle family under SPV_INTEL_subgroups. the
 * vendor lane is gated twice: ACLSPV_SUPPORT_INTEL in the build and
 * ACLSPV_CTX_FLAG0_VENDOR_INTEL on the context, and the caller declares the
 * extension and capability. */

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
	const char*		ARG[] = {__ACLSPV_RSC_DIR "/test/comp-intel/grp-intel-shuffle.1.3.c", ACLTEST_DEV_INC, ACLTEST_BUILD_INC};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	acltest_spirv_stats	stats;
	aclspv_compile_t	RET;

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0 = ACLSPV_CTX_FLAG0_SYMBOL
		| ACLSPV_CTX_FLAG0_VENDOR_INTEL;
	usrcfg.m_ver_spv = aclspv_ver_spv(1, 3);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[grp-intel-shuffle] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	if(!aclspv_add_extension_from_ctx(&CTX, "SPV_INTEL_subgroups")
			|| !aclspv_add_capability_from_ctx(
				&CTX, SpvCapabilitySubgroupShuffleINTEL)) {
		fputs("[grp-intel-shuffle] declaration failed\n", stderr);
		aclspv_fini_ctx(&CTX);
		return EXIT_FAILURE;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, 0, 0, ARG, 5, 0);

	if(!CTX.m_err)
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);

	printf("aclspv_compile: %d\n", (int)RET);

	if(RET != ACLSPV_COMPILE_OK || !spirv) {
		fprintf(stderr, "[grp-intel-shuffle] compile failed: %d\n",
				(int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[grp-intel-shuffle] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_has_capability(spirv, count,
				(unsigned)SpvCapabilitySubgroupShuffleINTEL)) {
		fputs("[grp-intel-shuffle] no SubgroupShuffleINTEL capability\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_count_op(spirv, count,
				(unsigned)SpvOpSubgroupShuffleINTEL) != 1
			|| acltest_spirv_count_op(spirv, count,
				(unsigned)SpvOpSubgroupShuffleDownINTEL) != 1
			|| acltest_spirv_count_op(spirv, count,
				(unsigned)SpvOpSubgroupShuffleUpINTEL) != 1
			|| acltest_spirv_count_op(spirv, count,
				(unsigned)SpvOpSubgroupShuffleXorINTEL) != 1) {
		fputs("[grp-intel-shuffle] missing INTEL shuffle opcode\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[grp-intel-shuffle] cannot write %s\n",
					ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
