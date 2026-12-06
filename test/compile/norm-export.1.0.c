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
 * exporting a function.
 *
 * `visibility("default")` exports; `visibility("hidden")` never does; a
 * plain declaration follows ACLSPV_CTX_FLAG0_EXPORT_BY_DEFAULT.
 * */
/** C90 caps a concatenated string literal at 509 characters. */

/** count LinkageAttributes decorations. */
static unsigned s_count_linkage(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c
		) {
	aclspv_wrdcount_t	i = 5;
	unsigned		n = 0;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			break;

		if((unsigned)(rd[i] & 0xFFFFu) == (unsigned)SpvOpDecorate
				&& wc >= 3
				&& (unsigned)(rd[i + 2] & 0xFFFFu)
					== (unsigned)SpvDecorationLinkageAttributes)
			++n;

		i += wc;
	}

	return n;
}

static int s_run(aclspv_wrd_t c_flag0, unsigned c_expected, aclspv_wrd_t** r_spv, aclspv_wrdcount_t* r_count) {
	const char*		ARG[] = {__ACLSPV_RSC_DIR "/test/compile/norm-export.1.0.c"};
	aclspv_compile_t	RET;
	acltest_spirv_stats	stats;
	unsigned		c_link;

	RET = dbg_aclspv_compile_src(ARG[0], r_count
			, r_spv
			, 0
			, c_flag0
			);

	printf("aclspv_compile: %d\n", (int)RET);
	printf("output spirv: %p, %u\n", (void*)*r_spv, *r_count);

	if(RET != ACLSPV_COMPILE_OK || !*r_spv) {
		fprintf(stderr, "[export] compile failed: %d\n", (int)RET);
		return 1;
	}

	if(acltest_spirv_scan(*r_spv, *r_count, &stats) != 0) {
		fputs("[export] malformed spir-v instruction stream\n", stderr);
		return 1;
	}

	c_link = s_count_linkage(*r_spv, *r_count);

	printf("linkage=%u expected=%u\n", c_link, c_expected);

	if(c_link != c_expected) {
		fprintf(stderr, "[export] linkage decorations: %u, expected %u\n"
				, c_link, c_expected);
		return 1;
	}

	return 0;
}

int main(void) {
	aclspv_wrd_t*		spv = 0;
	aclspv_wrdcount_t	count = 0;

	/** explicit export only: `exported`, not `hidden_fn` / `plain`, plus the
	 * import declaration. */
	if(s_run(0, 2, &spv, &count))
		return EXIT_FAILURE;

	free(spv);

	/** export-by-default: `exported` and `plain`, still not `hidden_fn` or the
	 * import. */
	if(s_run(ACLSPV_CTX_FLAG0_EXPORT_BY_DEFAULT, 3, &spv, &count))
		return EXIT_FAILURE;

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[export] cannot write %s\n", ACLTEST_OUT);
			free(spv);
			return EXIT_FAILURE;
		}

		fwrite(spv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spv);
	return EXIT_SUCCESS;
}
