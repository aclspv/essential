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
 * multi-return always_inline bodies are inlined through the
 * single-iteration loop scaffold: every return becomes a branch to the
 * loop continue target and the result/done flag are carried by loop-header
 * phis. a return under a nested loop is not a structured exit and still
 * stays an OpFunctionCall. a return nested in a loop that is *mandatory*
 * (always_inline) is a rejection, not a silent fallback.
 *
 * a body the module inlines has no OpFunction of its own: the module carries
 * only the carved copies, so the always_inline bodies (pick, both, sw) do not
 * appear as OpFunction at all.
 *
 * also covers the inline policy: a plain `i32 f()` must still emit
 * `Inline` function control (only `noinline` opts out).
 * */

/** walk OpFunction control words: [op][ret ty][id][control][fn ty]. */
static int s_count_fnctrl(const aclspv_wrd_t* rd, aclspv_wrdcount_t c) {
	aclspv_wrdcount_t i = 5;
	unsigned n_inline = 0, n_dont = 0, n_none = 0;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);
		const unsigned op = (unsigned)(rd[i] & 0xFFFFu);

		if(!wc || i + wc > c)
			return 1;

		if(op == (unsigned)ACLTEST_SPV_OP_FUNCTION && wc >= 5) {
			const aclspv_wrd_t ctrl = rd[i + 3];

			if(ctrl & (aclspv_wrd_t)ACLTEST_SPV_FNCTRL_INLINE)
				++n_inline;
			else if(ctrl & (aclspv_wrd_t)ACLTEST_SPV_FNCTRL_DONT_INLINE)
				++n_dont;
			else
				++n_none;
		}

		i += wc;
	}

	printf("fnctrl: inline=%u dontinline=%u none=%u\n", n_inline, n_dont, n_none);

	/** loopret (noinline, its body is not carvable) and ni (noinline) remain
	 * calls; the always_inline bodies are carved into the entry and have no
	 * OpFunction of their own, and the plain one was not asked to inline. */
	return (n_inline == 1 && n_dont == 2 && n_none == 1) ? 0 : 1;
}

int main(void) {
	const char* ARG[] = {__ACLSPV_RSC_DIR "/test/compile/inline-multiret.1.0.c"};
	aclspv_compile_t RET;
	aclspv_wrd_t* spirv = 0;
	aclspv_wrdcount_t count = 0;
	unsigned calls;
	acltest_spirv_stats stats;

	RET = dbg_aclspv_compile_src(ARG[0], &count, &spirv, 0, 0);

	printf("aclspv_compile: %d\n", (int)RET);
	printf("output spirv: %p, %u\n", (void*)spirv, count);

	if(RET != ACLSPV_COMPILE_OK || !spirv) {
		fprintf(stderr, "[inline-multiret] compile failed: %d\n", (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats)) {
		fputs("[inline-multiret] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	calls = acltest_spirv_count_op(spirv, count, (unsigned)ACLTEST_SPV_OP_FUNCTION_CALL);

	/** loopret (noinline, its body is not carvable), ni and plain remain
	 * calls; the three always_inline bodies are carved into the entry. */
	if(calls != 3) {
		fprintf(stderr, "[inline-multiret] unexpected OpFunctionCall count: %u\n", calls);
		free(spirv);
		return EXIT_FAILURE;
	}

	/** the control mask: `noinline` opts out and stays emitted, the plain
	 * function says Inline (a downstream inliner may take it), the three
	 * always_inline bodies are carved and not emitted, and the entry point
	 * carries none. */
	if(s_count_fnctrl(spirv, count) != 0) {
		fputs("[inline-multiret] unexpected OpFunction control\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[inline-multiret] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
