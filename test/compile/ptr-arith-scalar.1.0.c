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

/** pointer arithmetic on a pointer to a DEFAULT SCALAR (`i32*`).
 *
 * `i32` is not a type NODE: its id IS its type, and `aclty_find` answers null
 * for it. every classification that walks a pointer's pointee has to know that,
 * or it reads the plain steppable case as a failure — which is what made
 * `i32* p; p[1]` emit an `OpAccessChain` into a non-composite type, and made a
 * subscript through such a pointer report "neither an array nor a pointer".
 *
 * the module carries the step: `OpPtrAccessChain`, scaled by the `ArrayStride`
 * the pointer type derives from `sizeof(i32)` — 4 — under the physical model
 * that defines a step at all.
 * */
static const char* const s_lines[] = {
"typedef int i32;\n",
"i32 second(i32* p __attribute__((annotate(\"aclspv_storage_class(12)\")))) {\n",
"    return p[1];\n",
"}\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
"void t(\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) i32* io\n",
") {\n",
"    io[0] = second(io);\n",
"}\n",
};
static char s_src[2048];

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
	aclspv_wrd_t		stride = 0;
	aclspv_wrdcount_t	i;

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
	usrcfg.m_mdl_addr	= SpvAddressingModelPhysical64;
	usrcfg.m_ver_spv	= aclspv_ver_spv(1, 6);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[ptr-arith-scalar] init failed\n", stderr);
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
		fprintf(stderr, "[ptr-arith-scalar] compile failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	if(!spirv) {
		fputs("[ptr-arith-scalar] compile produced no spir-v\n", stderr);
		return EXIT_FAILURE;
	}

	printf("ptr access chain: %u\n"
			, s_count_op(spirv, count, (unsigned)SpvOpPtrAccessChain));

	if(!s_count_op(spirv, count, (unsigned)SpvOpPtrAccessChain)) {
		fputs("[ptr-arith-scalar] the pointer step is missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	/** `sizeof(i32)` — the stride is derived from the pointee, and a
	 * validator cannot check the NUMBER for us. */
	for(i = 5; i < count; ) {
		const unsigned wc = (unsigned)(spirv[i] >> 16);

		if(!wc || i + wc > count)
			break;

		if((spirv[i] & 0xffff) == (aclspv_wrd_t)SpvOpDecorate
				&& spirv[i + 2] == (aclspv_wrd_t)SpvDecorationArrayStride
				&& spirv[i + 3] == 4) {
			stride = 4;
			break;
		}

		i += wc;
	}

	printf("scalar stride: %u\n", (unsigned)stride);

	if(stride != 4) {
		fputs("[ptr-arith-scalar] the derived stride is not sizeof(i32)\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[ptr-arith-scalar] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
