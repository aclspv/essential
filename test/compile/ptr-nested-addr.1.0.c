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

/** the ADDRESS of a subscript of a subscript: `p = &a[i][j]`.
 *
 * the address-of marks its operand slot with ADDR_OF_ELM, and that flag makes
 * EVERY level of a nested subscript hand back an ADDRESS instead of a value.
 * the operand's own carve then writes its extra over that same slot — so the
 * flag has to be carried across that write, exactly like the purity bits
 * beside it. without it the outer level typed its element one step short
 * (`ptr -> int[3]` for an `int*`), which the assignment then refused.
 *
 * the base a level layers on is the view the level BELOW named: for `a[i][j]`
 * that is the view of `a[i]`, and for a run-time index it is the same, since
 * the index is an instruction of its own by then.
 * */
static const char* const s_lines[] = {
"typedef int i32;\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
"void t(\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) i32* io\n",
") {\n",
"    i32 a[3][3];\n",
"    i32 c[2][2][2];\n",
"    i32* p;\n",
"    int i;\n",
"    i = io[0];\n",
"    a[1][2] = 3;\n",
"    p = &a[1][2];\n",
"    io[1] = p[0];\n",
"    p[0] = 7;\n",
"    io[2] = a[1][2];\n",
"    p = &a[i][1];\n",
"    io[3] = p[0];\n",
"    p = &a[i][i];\n",
"    io[4] = p[0];\n",
"    c[1][0][1] = 5;\n",
"    p = &c[1][0][1];\n",
"    io[5] = p[0];\n",
"}\n",
};
static char s_src[4096];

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
		fputs("[ptr-nested-addr] init failed\n", stderr);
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
		fprintf(stderr, "[ptr-nested-addr] compile failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	if(!spirv) {
		fputs("[ptr-nested-addr] compile produced no spir-v\n", stderr);
		return EXIT_FAILURE;
	}

	printf("access chain: %u\n"
			, s_count_op(spirv, count, (unsigned)SpvOpAccessChain));

	/** every address is one `OpAccessChain` per level: 2 + 2 + 2 + 3, plus
	 * the ones the reads and the stores make. */
	if(s_count_op(spirv, count, (unsigned)SpvOpAccessChain) < 9) {
		fputs("[ptr-nested-addr] the chains are missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[ptr-nested-addr] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
