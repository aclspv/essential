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

#include <aclspv.hh>
#include <fstream>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <acltest/srcdir.h>
#include <acltest/compile.h>
#include <acltest/spirv.h>

#include <ae2f/Keys.h>

/** the Kernel async copy / wait-events pair: `OpGroupAsyncCopy` returns an
 * `OpTypeEvent`, and `OpGroupWaitEvents` is result-less. */

static int s_has_capability(
		const aclspv::wrd_t*	rd,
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

int main(void);

int main(void) {
	const char*		ARG[] = {__ACLSPV_RSC_DIR "/test/compile/group-async-copy.1.0.c", "-I", __ACLSPV_RSC_DIR "/inc", "-I", __ACLSPV_BUILD_DIR "/3rdinc"};
	aclspv_compile_t	RET;
	aclspv::wrd_t*		spirv0 = 0;
	aclspv_wrdcount_t	count = 0;
	acltest_spirv_stats	stats;

	{
		aclspv::usrcfg_t cfg;
		memset(&cfg, 0, sizeof(cfg));
		cfg.m_flag0 = ACLSPV_CTX_FLAG0_SYMBOL;
		cfg.m_mdl_mem = SpvMemoryModelOpenCL;
		cfg.m_mdl_addr = SpvAddressingModelPhysical64;
		cfg.m_ver_spv = aclspv_ver_spv(1, 0);

		aclspv::ctx CTX(cfg);

		RET = CTX.build3(NULL, 0, ARG, 3, 0);

		printf("aclspv_compile: %d\n", (int)RET);

		if(RET != ACLSPV_COMPILE_OK) {
			fprintf(stderr, "[group-async] compile failed: %d\n", (int)RET);
			return EXIT_FAILURE;
		}

		RET = CTX.dump_output(count, spirv0);
		if(RET != ACLSPV_COMPILE_OK || !spirv0) {
			fprintf(stderr, "[group-async] dump failed: %d\n", (int)RET);
			return EXIT_FAILURE;
		}
	}

	if(acltest_spirv_scan(spirv0, count, &stats) != 0) {
		fputs("[group-async] malformed spir-v instruction stream\n", stderr);
		free(spirv0);
		return EXIT_FAILURE;
	}

	if(!s_has_capability(spirv0, count, (unsigned)SpvCapabilityKernel)) {
		fputs("[group-async] no Kernel capability\n", stderr);
		free(spirv0);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_count_op(spirv0, count,
				(unsigned)SpvOpTypeEvent) != 1) {
		fputs("[group-async] no OpTypeEvent\n", stderr);
		free(spirv0);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_count_op(spirv0, count,
				(unsigned)SpvOpGroupAsyncCopy) != 1
			|| acltest_spirv_count_op(spirv0, count,
				(unsigned)SpvOpGroupWaitEvents) != 1) {
		fputs("[group-async] missing async copy or wait events\n", stderr);
		free(spirv0);
		return EXIT_FAILURE;
	}

	{
		std::ofstream ofs(ACLTEST_OUT, std::ios::binary);

		if(!ofs.is_open()) {
			fprintf(stderr, "[group-async] cannot write %s\n", ACLTEST_OUT);
			free(spirv0);
			return EXIT_FAILURE;
		}

		ofs.write(reinterpret_cast<char*>(spirv0),
				static_cast<std::streamsize>(
					static_cast<size_t>(count) * sizeof(aclspv::wrd_t)));
	}

	free(spirv0);
	return EXIT_SUCCESS;
}
