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
 *
 * See the LICENSE file for the full text, including LLVM Exceptions.
 */

#include <aclspv.h>
#include <stdio.h>
#include <stdlib.h>

#include <acltest/srcdir.h>
#include <acltest/compile.h>
#include <acltest/spirv.h>

/** the screen-space derivative family: `__builtin_spirv_fwidth` (clang's own
 * spelling) and the `aclspv_` fine / coarse forms, each a CORE instruction
 * and NOT an extinst. every call lowers to exactly one `Op` in the module and
 * no `OpExtInst` is emitted for the family. */

int main(void);

int main(void) {
	static const struct {
		unsigned	m_op;
		const char*	m_name;
		unsigned	m_count;
	} EXPECT[] = {
		{ ACLTEST_SPV_OP_FWIDTH,		"OpFwidth",		1 },
		{ ACLTEST_SPV_OP_DPDX,			"OpDPdx",		1 },
		{ ACLTEST_SPV_OP_DPDY,			"OpDPdy",		1 },
		{ ACLTEST_SPV_OP_DPDX_FINE,		"OpDPdxFine",		1 },
		/** the plain and the postfixed `_v1` spelling both lower here. */
		{ ACLTEST_SPV_OP_FWIDTH_FINE,		"OpFwidthFine",		2 },
		{ ACLTEST_SPV_OP_FWIDTH_COARSE,	"OpFwidthCoarse",	1 }
	};

	const char*		PATH = __ACLSPV_RSC_DIR "/test/compile/builtin-spirv-deriv.c";
	aclspv_compile_t	RET;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	acltest_spirv_stats	stats;
	size_t			i;

	RET = dbg_aclspv_compile_src(PATH, &count, &spirv, 0,
			ACLSPV_CTX_FLAG0_SYMBOL);

	printf("aclspv_compile: %d\n", (int)RET);

	if(RET != ACLSPV_COMPILE_OK || !spirv) {
		fprintf(stderr, "[spirv-deriv] compile failed: %d\n", (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0 || !stats.m_targets_ok) {
		fputs("[spirv-deriv] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	for(i = 0; i < sizeof(EXPECT) / sizeof(EXPECT[0]); ++i) {
		const unsigned N = acltest_spirv_count_op(
				spirv, count, EXPECT[i].m_op);

		printf("[spirv-deriv] %s=%u\n", EXPECT[i].m_name, N);

		if(N != EXPECT[i].m_count) {
			fprintf(stderr, "[spirv-deriv] %s: %u, expected %u\n"
					, EXPECT[i].m_name, N, EXPECT[i].m_count);
			free(spirv);
			return EXIT_FAILURE;
		}
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[spirv-deriv] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
