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

/** `aclspv-dev/barrier.h`'s `__event_t` carrier in the Kernel lane. */

int main(void) {
	const char*		ARG[] = {
		__ACLSPV_RSC_DIR "/test/hdr/event.1.0.c",
		ACLTEST_DEV_INC, ACLTEST_BUILD_INC
	};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	aclspv_compile_t	RET;
	acltest_spirv_stats	stats;

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0		= ACLSPV_CTX_FLAG0_SYMBOL;
	usrcfg.m_mdl_mem	= SpvMemoryModelOpenCL;
	usrcfg.m_mdl_addr	= SpvAddressingModelPhysical64;

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[hdr-event] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, 0, 0, ARG, 5, 0);

	if(!CTX.m_err)
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);

	printf("aclspv_compile: %d\n", (int)RET);

	if(RET != ACLSPV_COMPILE_OK || !spirv) {
		fprintf(stderr, "[hdr-event] compile failed: %d\n", (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[hdr-event] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_count_op(spirv, count,
				(unsigned)SpvOpTypeEvent) != 1) {
		fputs("[hdr-event] no OpTypeEvent\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_count_op(spirv, count,
				(unsigned)SpvOpGroupAsyncCopy) != 1
			|| acltest_spirv_count_op(spirv, count,
				(unsigned)SpvOpGroupWaitEvents) != 1) {
		fputs("[hdr-event] missing async copy or wait events\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[hdr-event] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
