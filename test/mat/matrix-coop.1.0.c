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

#include <acltest/onefile.h>
#include <acltest/spirv.h>

/** a cooperative matrix is a different SPIR-V type.
 *
 * `aclspv_mat_coop(#scope, #use)` marks the struct as an opaque cooperative
 * matrix, so the type layer must emit `OpTypeCooperativeMatrixKHR` — the
 * component, the scope, the tile shape and the use are its operands — and not
 * an `OpTypeMatrix`. the shape still comes from the struct: the vector width is
 * the row count and the column array's length is the column count.
 * */
static const char* const s_lines[] = {
"typedef float f4 __attribute__((ext_vector_type(4)));\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #0)\")))\n",
"    struct { f4 m_col[4]; } f32_coop4x4;\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(&0, &1)\")))\n",
"    struct { f4 m_col[4]; } f32_coop4x4_spec;\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
"void t(void) {\n",
"    f32_coop4x4 m;\n",
"    f32_coop4x4_spec s;\n",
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

int main(void);

int main(void) {
	struct CXUnsavedFile	files[2];
	const char*		ARG[] = {"main.c"};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	acltest_spirv_stats	stats;

	acltestcfg();
	acltest_concat(s_src, s_lines, (unsigned)(sizeof(s_lines) / sizeof(s_lines[0])));

	files[0].Contents	= s_src;
	files[0].Filename	= "main.c";
	files[0].Length		= (unsigned long)strlen(s_src);

	files[1].Contents	= s_oclbase;
	files[1].Filename	= "opencl-c-base.h";
	files[1].Length		= sizeof(s_oclbase) - 1;

	/** a cooperative matrix needs the Vulkan memory model: its load and store
	 * carry a Memory Operand. */
	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0 = ACLSPV_CTX_FLAG0_SYMBOL;
	usrcfg.m_mdl_mem = SpvMemoryModelVulkan;
	usrcfg.m_ver_spv = aclspv_ver_spv(1, 6);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[matrix-coop] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, files, 2, ARG, 1, 0);

	if(!CTX.m_err) {
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);
	}

	aclspv_fini_ctx(&CTX);

	{
		const aclspv_compile_t RET = CTX.m_err;

	printf("aclspv_compile: %d\n", (int)RET);
	printf("output spirv: %p, %u\n", (void*)spirv, count);

	if(RET != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[matrix-coop] compile failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	if(!spirv) {
		fputs("[matrix-coop] compile produced no spir-v\n", stderr);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[matrix-coop] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_has_op(spirv, count, (unsigned)SpvOpTypeCooperativeMatrixKHR)) {
		fputs("[matrix-coop] no OpTypeCooperativeMatrixKHR\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	/** the `&id` form names specialization constants, not literals. */
	if(!s_has_op(spirv, count, (unsigned)SpvOpSpecConstant)) {
		fputs("[matrix-coop] the &id operands are not specialization constants\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(s_has_op(spirv, count, (unsigned)SpvOpTypeMatrix)) {
		fputs("[matrix-coop] a cooperative matrix must not be an OpTypeMatrix\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[matrix-coop] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
	}
}
