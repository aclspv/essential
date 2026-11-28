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

#include <aclspv.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <acltest/onefile.h>
#include <acltest/spirv.h>

/** `aclspv_mat_coop_cvrtuse` between two integer cooperative matrices of ONE
 * width: the `Use` moves AND the component's signedness changes.
 *
 * `OpCooperativeMatrixConvertUseEXT` names the `Use`; what the extension says
 * about the component is what this test pins — the pair must be one bit width,
 * and `spirv-val` decides whether the instruction takes it.
 * */
static const char* const s_lines[] = {
"typedef int i32;\n",
"typedef unsigned u32;\n",
"typedef i32 i32x4 __attribute__((ext_vector_type(4)));\n",
"typedef u32 u32x4 __attribute__((ext_vector_type(4)));\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #2)\")))\n",
"    struct { i32x4 c[4]; } acc_i32;\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #0)\")))\n",
"    struct { u32x4 c[4]; } a_u32;\n",
"acc_i32 aclspv_coopload_acc(const i32* p) __attribute__((overloadable));\n",
"a_u32 aclspv_coopload_a(const u32* p) __attribute__((overloadable));\n",
"void aclspv_coopstore_a(u32* p, a_u32 m) __attribute__((overloadable));\n",
"void aclspv_coopstore_acc(i32* p, acc_i32 m) __attribute__((overloadable));\n",
"acc_i32 aclspv_mat_coop_cvrtuse(a_u32 m) __attribute__((overloadable));\n",
"a_u32 aclspv_mat_coop_cvrtuse(acc_i32 m) __attribute__((overloadable));\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
"void t(\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) i32* in,\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) u32* out\n",
") {\n",
"    acc_i32 r;\n",
"    a_u32 a;\n",
"    a = aclspv_coopload_a(out);\n",
"    r = aclspv_mat_coop_cvrtuse(a);\n",
"    aclspv_coopstore_acc(in, r);\n",
"    a = aclspv_mat_coop_cvrtuse(r);\n",
"    aclspv_coopstore_a(out, a);\n",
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
	usrcfg.m_flag0		= ACLSPV_CTX_FLAG0_SYMBOL
		| ACLSPV_CTX_FLAG0_KILL_ON_DIAGNOSTICS;
	usrcfg.m_mdl_mem	= SpvMemoryModelVulkan;
	usrcfg.m_ver_spv	= aclspv_ver_spv(1, 6);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[matrix-coop-cvrtuse-sign] init failed\n", stderr);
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
		fprintf(stderr, "[matrix-coop-cvrtuse-sign] compile failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	if(!spirv) {
		fputs("[matrix-coop-cvrtuse-sign] compile produced no spir-v\n", stderr);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[matrix-coop-cvrtuse-sign] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	printf("convert use: %u\n"
			, s_count_op(spirv, count
				, (unsigned)SpvOpCooperativeMatrixConvertUseEXT));

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[matrix-coop-cvrtuse-sign] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
