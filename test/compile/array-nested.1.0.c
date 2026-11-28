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

#include <acltest/onefile.h>

/** a subscript of a subscript: `a[i][j]`, and deeper.
 *
 * one level is one `OpAccessChain` over a register. a NESTED subscript has no
 * register to start from — its base is another subscript — so the base is
 * resolved first, recursively, into the view IT names, and this level's step
 * lands on that view. the module the file writes is the proof: one
 * `OpAccessChain` per level, in source order, and a validator accepts them.
 *
 * the shapes that reach it differ only in where the first level starts: a
 * local variable, a BLOCK member named through a pointer (`b->m[i][j]`), and a
 * pointer to an array (`p[i][j]` — no pointer arithmetic, the pointee IS the
 * array). the inner arrays carry their own `ArrayStride`, derived from the
 * layout, so a deeper element is where the host side put it.
 * */
static const char* const s_lines[] = {
"typedef int i32;\n",
"typedef struct { i32 m[3][3]; } blk;\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
"void t(\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) blk* b,\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) i32 (*p)[3],\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) i32* io\n",
") {\n",
"    i32 a[2][3][4];\n",
"    int i, j, k;\n",
"    i = io[0];\n",
"    j = io[1];\n",
"    k = io[2];\n",
"    a[i][j][k] = 5;\n",
"    a[i][j][k] += 1;\n",
"    io[3] = a[1][2][3];\n",
"    b->m[i][j] = 7;\n",
"    io[4] = b->m[2][i];\n",
"    io[5] = p[1][i];\n",
"}\n",
};
static char s_src[4096];

/** the `ArrayStride` a type id carries, or 0. */
static aclspv_wrd_t s_stride_of(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		aclspv_wrd_t		c_ty
		) {
	aclspv_wrdcount_t	i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);
		const unsigned op = (unsigned)(rd[i] & 0xffff);

		if(!wc || i + wc > c)
			return 0;

		if(op == (unsigned)SpvOpDecorate && wc == 4
				&& rd[i + 1] == c_ty
				&& rd[i + 2] == (aclspv_wrd_t)SpvDecorationArrayStride)
			return rd[i + 3];

		i += wc;
	}

	return 0;
}

/** 1 when some array type has exactly `c_stride`. the ids are the compiler's,
 * so the STRIDE is what a test can name. */
static int s_has_stride(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		aclspv_wrd_t		c_stride
		) {
	aclspv_wrdcount_t	i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);
		const unsigned op = (unsigned)(rd[i] & 0xffff);

		if(!wc || i + wc > c)
			return 0;

		if(op == (unsigned)SpvOpDecorate && wc == 4
				&& rd[i + 2] == (aclspv_wrd_t)SpvDecorationArrayStride
				&& rd[i + 3] == c_stride)
			return 1;

		i += wc;
	}

	return 0;
}

int main(void) {
	struct CXUnsavedFile	files[2];
	const char*		ARG[] = {"main.c"};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	aclspv_compile_t	RET;

	acltestcfg();
	acltest_concat(s_src, s_lines, (unsigned)(sizeof(s_lines) / sizeof(s_lines[0])));

	files[0].Contents	= s_src;
	files[0].Filename	= "main.c";
	files[0].Length		= (unsigned long)strlen(s_src);

	files[1].Contents	= s_oclbase;
	files[1].Filename	= "opencl-c-base.h";
	files[1].Length		= sizeof(s_oclbase) - 1;

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0		= ACLSPV_CTX_FLAG0_SYMBOL
		| ACLSPV_CTX_FLAG0_KILL_ON_DIAGNOSTICS;
	usrcfg.m_mdl_mem	= SpvMemoryModelVulkan;
	usrcfg.m_ver_spv	= aclspv_ver_spv(1, 6);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[array-nested] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, files, 2, ARG, 1, 0);

	if(!CTX.m_err) {
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);
	}

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);

	printf("aclspv_compile: %d\n", (int)RET);
	printf("output spirv: %p, %u\n", (void*)spirv, count);

	if(RET != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[array-nested] compile failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	if(!spirv) {
		fputs("[array-nested] compile produced no spir-v\n", stderr);
		return EXIT_FAILURE;
	}

	/** the inner arrays carry their own step: `int[3]` (4) and `int[3][3]`
	 * (3 * 4 = 12). a deeper element is where the host side put it. */
	printf("stride %u present: %d\n", 4u
			, s_has_stride(spirv, count, 4));
	printf("stride %u present: %d\n", 12u
			, s_has_stride(spirv, count, 12));

	if(!s_has_stride(spirv, count, 4)
			|| !s_has_stride(spirv, count, 12)) {
		fputs("[array-nested] a nested array's stride is missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	(void)s_stride_of;

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[array-nested] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
