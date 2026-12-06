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
 * the purity half of the `OpFunction` control mask.
 *
 * add3 reads and writes nothing it does not own: the analysed body is both
 * Const and Pure. ext has no body, so its declared `pure` is what the
 * declaration can carry: Pure only.
 *
 * readp reads through its pointer parameter: external state, so Pure only.
 * fwd only forwards to readp: the call's callee promise propagates, so fwd
 * is Pure only as well — not Const. the entry point carries neither.
 * */

struct s_ctrl {
	unsigned	m_fn;
	unsigned	m_const;
	unsigned	m_pure;
};

/** count OpFunction by purity bits: [header][ret][id][control][type]. */
static int s_count_ctrl(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		struct s_ctrl*		wr
		) {
	aclspv_wrdcount_t i = 5;

	wr->m_fn	= 0;
	wr->m_const	= 0;
	wr->m_pure	= 0;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);
		const unsigned op = (unsigned)(rd[i] & 0xFFFFu);

		if(!wc || i + wc > c)
			return 1;

		if(op == (unsigned)SpvOpFunction && wc >= 5) {
			const aclspv_wrd_t ctrl = rd[i + 3];

			++wr->m_fn;
			if(ctrl & (aclspv_wrd_t)SpvFunctionControlConstMask)
				++wr->m_const;
			if(ctrl & (aclspv_wrd_t)SpvFunctionControlPureMask)
				++wr->m_pure;
		}

		i += wc;
	}

	return 0;
}

int main(void) {
	const char*		ARG[] = {__ACLSPV_RSC_DIR "/test/compile/norm-pure.1.0.c"};
	aclspv_compile_t	RET;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	acltest_spirv_stats	stats;
	struct s_ctrl		ctrl;

	RET = dbg_aclspv_compile_src(ARG[0], &count
			, &spirv
			, 0
			, 0
			);

	printf("aclspv_compile: %d\n", (int)RET);
	printf("output spirv: %p, %u\n", (void*)spirv, count);

	if(RET != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[norm-pure] compile failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	if(!spirv) {
		fputs("[norm-pure] compile produced no spir-v\n", stderr);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[norm-pure] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(s_count_ctrl(spirv, count, &ctrl)) {
		fputs("[norm-pure] malformed OpFunction\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	printf("fn=%u const=%u pure=%u\n", ctrl.m_fn, ctrl.m_const, ctrl.m_pure);

	/** add3, ext, readp, fwd, and the entry point. the call in fwd keeps
	 * it Pure, not Const. */
	if(ctrl.m_fn != 5 || ctrl.m_const != 1 || ctrl.m_pure != 4) {
		fputs("[norm-pure] function control mismatch\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[norm-pure] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
