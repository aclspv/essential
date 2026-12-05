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

/** the cooperative operations take cooperative matrices only.
 *
 * `aclspv_mat_coop_fma(a, b, c)` is the product plus an accumulator, and
 * `aclspv_mat_coop_len(m)` is the component count the implementation gives that
 * matrix type — the shape is not the declaration's, since a cooperative matrix
 * is opaque.
 * */
static const char* const s_lines[] = {
"typedef float f32;\n",
"typedef unsigned int u32;\n",
"typedef f32 f32x4 __attribute__((ext_vector_type(4)));\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #0)\")))\n",
"    __attribute__((annotate(\"aclspv_rowmgr\")))\n",
"    struct { f32x4 c[4]; } coop_a;\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #1)\")))\n",
"    __attribute__((annotate(\"aclspv_rowmgr\")))\n",
"    struct { f32x4 c[4]; } coop_b;\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #2)\")))\n",
"    __attribute__((annotate(\"aclspv_rowmgr\")))\n",
"    struct { f32x4 c[4]; } coop_acc;\n",
"coop_a aclspv_mat_coopload_a(const f32* p) __attribute__((overloadable));\n",
"coop_b aclspv_mat_coopload_b(f32* p) __attribute__((overloadable));\n",
"void aclspv_mat_coopstore(f32* p, coop_acc m) __attribute__((overloadable));\n",
"coop_acc aclspv_mat_coop_fma(coop_a a, coop_b b, coop_acc c) __attribute__((overloadable));\n",
"u32 aclspv_mat_coop_len(coop_acc m) __attribute__((overloadable));\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
"void t(\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) f32* in,\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) f32* out,\n",
"    __attribute__((annotate(\"aclspv_storage_class(3)\"))) u32* n\n",
") {\n",
"    coop_a a;\n",
"    coop_b b;\n",
"    coop_acc c;\n",
"    coop_acc r;\n",
"    a = aclspv_mat_coopload_a(in);\n",
"    b = aclspv_mat_coopload_b(out);\n",
"    r = aclspv_mat_coop_fma(a, b, c);\n",
"    *n = aclspv_mat_coop_len(r);\n",
"    aclspv_mat_coopstore(out, r);\n",
"}\n",
};
static char s_src[2048];

/** 1 when an instruction `c_op` exists. */
static int s_has_op(const aclspv_wrd_t* rd, aclspv_wrdcount_t c, unsigned c_op) {
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);
		const unsigned op = (unsigned)(rd[i] & 0xffff);

		if(!wc || i + wc > c)
			return 0;

		if(op == c_op)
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
	usrcfg.m_flag0		= ACLSPV_CTX_FLAG0_SYMBOL;
	usrcfg.m_mdl_mem	= SpvMemoryModelVulkan;
	usrcfg.m_ver_spv	= aclspv_ver_spv(1, 6);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[matrix-coop-op] init failed\n", stderr);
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
		fprintf(stderr, "[matrix-coop-op] compile failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	if(!spirv) {
		fputs("[matrix-coop-op] compile produced no spir-v\n", stderr);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[matrix-coop-op] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_has_op(spirv, count, (unsigned)SpvOpCooperativeMatrixMulAddKHR)) {
		fputs("[matrix-coop-op] no OpCooperativeMatrixMulAddKHR\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_has_op(spirv, count, (unsigned)SpvOpCooperativeMatrixLengthKHR)) {
		fputs("[matrix-coop-op] no OpCooperativeMatrixLengthKHR\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[matrix-coop-op] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
