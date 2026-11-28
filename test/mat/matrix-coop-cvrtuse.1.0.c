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

/** `aclspv_mat_coop_cvrtuse` — `OpCooperativeMatrixConvertUseEXT`.
 *
 * from `SPV_EXT_cooperative_matrix_maintenance1`: the operand and the result
 * are the same tile with a different USE — an accumulator read as A or B, or
 * the reverse. the extension decorates the INSTRUCTION with
 * `CooperativeMatrixTransposeEXT` to transpose as part of the conversion, so
 * the call's declaration carries the `aclspv_mat_coop_transpose` annotation
 * rather than a type doing so.
 * */
static const char* const s_lines[] = {
"typedef float f32;\n",
"typedef f32 f32x4 __attribute__((ext_vector_type(4)));\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #2)\")))\n",
"    struct { f32x4 c[4]; } coop_acc;\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #0)\")))\n",
"    struct { f32x4 c[4]; } coop_a;\n",
"coop_acc aclspv_coopload_acc(const f32* p) __attribute__((overloadable));\n",
"coop_a aclspv_coopload_a(const f32* p) __attribute__((overloadable));\n",
"void aclspv_coopstore_acc(f32* p, coop_acc m) __attribute__((overloadable));\n",
"void aclspv_coopstore_a(f32* p, coop_a m) __attribute__((overloadable));\n",
"coop_a aclspv_mat_coop_cvrtuse(coop_acc m) __attribute__((overloadable));\n",
"coop_acc aclspv_mat_coop_cvrtuse(coop_a m) __attribute__((overloadable));\n",
"coop_a aclspv_mat_coop_cvrtuse_t(coop_acc m)\n",
"    __attribute__((overloadable))\n",
"    __attribute__((annotate(\"aclspv_mat_coop_transpose\")));\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
"void t(\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) f32* in,\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) f32* out\n",
") {\n",
"    coop_acc a;\n",
"    coop_acc c;\n",
"    coop_a b;\n",
"    a = aclspv_coopload_acc(in);\n",
"    b = aclspv_mat_coop_cvrtuse(a);\n",
"    aclspv_coopstore_a(out, b);\n",
"    b = aclspv_mat_coop_cvrtuse_t(a);\n",
"    aclspv_coopstore_a(out, b);\n",
"    b = aclspv_coopload_a(in);\n",
"    c = aclspv_mat_coop_cvrtuse(b);\n",
"    aclspv_coopstore_acc(out, c);\n",
"}\n",
};
static char s_src[2048];

/** the number of instructions with opcode `c_op`. */
static unsigned s_count_op(const aclspv_wrd_t* rd, aclspv_wrdcount_t c, unsigned c_op) {
	aclspv_wrdcount_t	i = 5;
	unsigned		n = 0;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);
		const unsigned op = (unsigned)(rd[i] & 0xffff);

		if(!wc || i + wc > c)
			return n;

		if(op == c_op)
			++n;

		i += wc;
	}

	return n;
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
		fputs("[matrix-coop-cvrtuse] init failed\n", stderr);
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
		fprintf(stderr, "[matrix-coop-cvrtuse] compile failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	if(!spirv) {
		fputs("[matrix-coop-cvrtuse] compile produced no spir-v\n", stderr);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[matrix-coop-cvrtuse] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	/** two accumulator-to-A conversions and one A-to-accumulator. */
	printf("convert-use instructions: %u\n"
			, s_count_op(spirv, count, (unsigned)SpvOpCooperativeMatrixConvertUseEXT));

	if(s_count_op(spirv, count, (unsigned)SpvOpCooperativeMatrixConvertUseEXT) != 3) {
		fputs("[matrix-coop-cvrtuse] the conversions are missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[matrix-coop-cvrtuse] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
