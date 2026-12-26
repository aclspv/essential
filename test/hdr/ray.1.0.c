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
 * `aclspv-dev/decor.h` + `aclspv-dev/entrypoint.h` for the ray generation stage.
 *
 * `_LaunchIdKHR` and `_LaunchSizeKHR` must reach the module as the built-ins
 * they name.
 * */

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
	const char*		ARG[] = {__ACLSPV_RSC_DIR "/test/hdr/ray.1.0.c"};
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
		fprintf(stderr, "[hdr-ray] compile failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	if(!spirv) {
		fputs("[hdr-ray] compile produced no spir-v\n", stderr);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[hdr-ray] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	/** `_LaunchIdKHR` and `_LaunchSizeKHR` are the built-ins the header
	 * names for the ray generation stage. */
	if(!s_decor_val(spirv, count, (unsigned)SpvDecorationBuiltIn,
				(unsigned)SpvBuiltInLaunchIdKHR)
			|| !s_decor_val(spirv, count, (unsigned)SpvDecorationBuiltIn,
				(unsigned)SpvBuiltInLaunchSizeKHR)) {
		fputs("[hdr-ray] a built-in decoration is missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[hdr-ray] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
