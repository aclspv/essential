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
 * `OpFunction` function control, read from the declaration when the function
 * is emitted.
 *
 * only an explicit `noinline` says DontInline; every other EMITTED function
 * says Inline, so a downstream inliner decides for itself.
 *
 * a function the module inlines has no OpFunction at all: its body is carved
 * at every call site.
 *
 * inl:   `always_inline` -> not emitted (carved at the call site)
 * never: `noinline`      -> DontInline
 * plain:                 -> Inline
 * t_ctrl, entry point    -> None (not a call target)
 * */

struct s_ctrl {
	unsigned	m_inline;
	unsigned	m_dont;
	unsigned	m_none;
};

/** count OpFunction by control mask: [header][ret][id][control][type]. */
static int s_count_ctrl(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		struct s_ctrl*		wr
		) {
	aclspv_wrdcount_t i = 5;

	wr->m_inline	= 0;
	wr->m_dont	= 0;
	wr->m_none	= 0;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);
		const unsigned op = (unsigned)(rd[i] & 0xFFFFu);

		if(!wc || i + wc > c)
			return 1;

		if(op == (unsigned)ACLTEST_SPV_OP_FUNCTION && wc >= 5) {
			const aclspv_wrd_t ctrl = rd[i + 3];

			if(ctrl & (aclspv_wrd_t)ACLTEST_SPV_FNCTRL_INLINE)
				++wr->m_inline;
			else if(ctrl & (aclspv_wrd_t)ACLTEST_SPV_FNCTRL_DONT_INLINE)
				++wr->m_dont;
			else
				++wr->m_none;
		}

		i += wc;
	}

	return 0;
}

int main(void) {
	const char*		ARG[] = {__ACLSPV_RSC_DIR "/test/compile/norm-inline.1.0.c"};
	aclspv_compile_t	RET;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	acltest_spirv_stats	stats;
	struct s_ctrl		ctrl;
	unsigned		c_fn;

	RET = dbg_aclspv_compile_src(ARG[0], &count
			, &spirv
			, 0
			, 0
			);

	printf("aclspv_compile: %d\n", (int)RET);
	printf("output spirv: %p, %u\n", (void*)spirv, count);

	if(RET != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[norm-inline] compile failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	if(!spirv) {
		fputs("[norm-inline] compile produced no spir-v\n", stderr);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[norm-inline] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	c_fn = acltest_spirv_count_op(spirv, count, (unsigned)ACLTEST_SPV_OP_FUNCTION);

	if(s_count_ctrl(spirv, count, &ctrl)) {
		fputs("[norm-inline] malformed OpFunction\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	printf("fn=%u inline=%u dontinline=%u none=%u\n"
			, c_fn, ctrl.m_inline, ctrl.m_dont, ctrl.m_none);

	/** the entry point is not a call target and carries no inline policy;
	 * `inl` is carved and not emitted; every other emitted function says
	 * Inline unless it is `noinline`. */
	if(c_fn != 3 || ctrl.m_inline != 1
			|| ctrl.m_dont != 1 || ctrl.m_none != 1) {
		fputs("[norm-inline] function control mismatch\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	/** always_inline is now inlined at the call site and has no OpFunction:
	 * only `never` and `plain` remain as OpFunctionCall. */
	if(acltest_spirv_count_op(spirv, count, (unsigned)ACLTEST_SPV_OP_FUNCTION_CALL) != 2) {
		fputs("[norm-inline] always_inline call was not inlined\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[norm-inline] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
