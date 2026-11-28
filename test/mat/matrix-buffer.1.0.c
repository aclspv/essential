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
#include <acltest/spirv.h>

/** a matrix in a buffer block carries its memory shape on the MEMBER.
 *
 * `MatrixStride` is the distance between the matrix's steps, and the major
 * order is not part of the type — column-major is the SPIR-V default, so only
 * `aclspv_rowmgr` adds a `RowMajor` decoration. both are member decorations of
 * the block struct, because that is where the matrix meets memory.
 * */
static const char* const s_lines[] = {
"typedef float f4 __attribute__((ext_vector_type(4)));\n",
"typedef __attribute__((annotate(\"aclspv_colmgr\")))\n",
"    struct { f4 m_col[4]; } mat_col;\n",
"typedef __attribute__((annotate(\"aclspv_rowmgr\")))\n",
"    struct { f4 m_row[4]; } mat_row;\n",
"struct buf_col { mat_col m; };\n",
"struct buf_row { mat_row m; };\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
"void t(\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) struct buf_row* r,\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) struct buf_col* c,\n",
"    __attribute__((annotate(\"aclspv_storage_class(3)\"))) f4* out\n",
") {\n",
"    *out = r->m.m_row[0] + c->m.m_col[1];\n",
"}\n",
};
static char s_src[2048];

/** 1 when a member decoration `c_decor` exists. */
static int s_has_mbr_decor(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		unsigned		c_decor
		) {
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);
		const unsigned op = (unsigned)(rd[i] & 0xffff);

		if(!wc || i + wc > c)
			return 0;

		if(op == (unsigned)SpvOpMemberDecorate
				&& wc >= 4
				&& rd[i + 3] == (aclspv_wrd_t)c_decor)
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
	acltest_spirv_stats	stats;

	acltestcfg();
	acltest_concat(s_src, s_lines, (unsigned)(sizeof(s_lines) / sizeof(s_lines[0])));

	files[0].Contents	= s_src;
	files[0].Filename	= "main.c";
	files[0].Length		= (unsigned long)strlen(s_src);

	files[1].Contents	= s_oclbase;
	files[1].Filename	= "opencl-c-base.h";
	files[1].Length		= sizeof(s_oclbase) - 1;

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0 = ACLSPV_CTX_FLAG0_SYMBOL;

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[matrix-buffer] init failed\n", stderr);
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
		fprintf(stderr, "[matrix-buffer] compile failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	if(!spirv) {
		fputs("[matrix-buffer] compile produced no spir-v\n", stderr);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[matrix-buffer] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_has_mbr_decor(spirv, count, (unsigned)SpvDecorationMatrixStride)) {
		fputs("[matrix-buffer] no member MatrixStride\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_has_mbr_decor(spirv, count, (unsigned)SpvDecorationRowMajor)) {
		fputs("[matrix-buffer] no member RowMajor for the row-major matrix\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[matrix-buffer] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
