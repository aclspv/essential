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

/**
 * the type arena is an `aclty_t` array, and every `aclty_t*` is a view into
 * it. a call that mints a type — a matrix member's stride vector, its
 * MatrixStride decoration, the member itself — can GROW that array and move
 * every node, so a pointer kept across such a call is stale.
 *
 * the default allocator hands back page-multiple blocks, which hides the
 * growth: the arena only moves once every few hundred types. the allocator
 * below returns the EXACT size it was asked for, so the arena moves on EVERY
 * append and the stale access is immediate. build with -fsanitize=address to
 * turn it into a hard error.
 * */
static const char* const s_lines[] = {
"typedef float f3 __attribute__((ext_vector_type(3)));\n",
"typedef float f4 __attribute__((ext_vector_type(4)));\n",
"typedef __attribute__((annotate(\"aclspv_colmgr\")))\n",
"    struct { f3 c[3]; } m3;\n",
"typedef __attribute__((annotate(\"aclspv_colmgr\")))\n",
"    struct { f4 c[4]; } m4;\n",
"struct block {\n",
"    m3 a;\n",
"    float pad;\n",
"    m4 b;\n",
"};\n",
"union ublock {\n",
"    m3 a;\n",
"    f4 b;\n",
"};\n",
/** a DECLARATION only: building its signature is enough to build the\n
 * parameter types, so the arena work happens without emitting a body. */
"void t(struct block* p, union ublock* u, f3* o3);\n",
};
static char s_src[1024];

/** the exact-size allocator this test needs. the arena calls it with the bytes
 * it wants and reads back `r_sz_real` as the capacity it got: reporting the
 * request verbatim means the next append always reallocates. */
static void* s_exact_malloc(
		aclspv_wrd_t		c_sz,
		aclspv_wrd_t* ae2f_restrict	r_sz_real,
		void* ae2f_restrict*	r_mem,
		ae2f_unused void*	h_usr
		) {
	void* p = malloc((size_t)c_sz);

	if(!p) {
		*r_sz_real = 0;
		return 0;
	}

	*r_sz_real = c_sz;
	return (*r_mem = p);
}

static void s_exact_free(void* fini_mem, aclspv_wrd_t c_sz, ae2f_unused void* h_usr) {
	(void)c_sz;
	free(fini_mem);
}

int main(void) {
	struct CXUnsavedFile	files[2];
	const char*		ARG[] = {"main.c"};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	acltest_spirv_stats	stats;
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
	usrcfg.m_flag0		= ACLSPV_CTX_FLAG0_SYMBOL;
	usrcfg.m_malloc		= s_exact_malloc;
	usrcfg.m_free		= s_exact_free;

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[matrix-arena] init failed\n", stderr);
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

	if(RET != ACLSPV_COMPILE_OK || !spirv) {
		fprintf(stderr, "[matrix-arena] compile failed: %d\n", (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[matrix-arena] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[matrix-arena] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
