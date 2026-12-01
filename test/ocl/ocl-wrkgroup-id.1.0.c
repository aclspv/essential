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

/** WorkgroupSize may take its values from the LocalSize execution mode.
 *
 * the entry point states LocalSize with `aclspv_execmode3(17, ...)` and
 * declares the `WorkgroupSize` built-in as a value.  no
 * `aclspv_wrkgroup_size` is needed.
 * */
static const char* const s_lines[] = {
"#define AC(a) __attribute__((annotate(a)))\n",
"typedef unsigned long u64;\n",
"typedef u64 u64x3 __attribute__((ext_vector_type(3)));\n",
"AC(\"aclspv_execmodel(6)\")\n",
"AC(\"aclspv_wrkgroup_size_id(#2, #1, #1)\")\n",
"void k(\n",
"    AC(\"aclspv_storage_class(1)\") AC(\"aclspv_bltin(25)\") u64x3 lsize,\n",
"    AC(\"aclspv_storage_class(5)\") u64 *out) {\n",
"    out[0] = lsize[0];\n",
"}\n",
};
static char s_src[2048];

static unsigned s_count_op(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		unsigned		c_op
		) {
	aclspv_wrdcount_t i = 5;
	unsigned n = 0;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return n;

		if((unsigned)(rd[i] & 0xffff) == c_op)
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
	unsigned		c_mode;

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
	usrcfg.m_mdl_mem = SpvMemoryModelOpenCL;
	usrcfg.m_mdl_addr = SpvAddressingModelPhysical64;
	usrcfg.m_ver_spv = aclspv_ver_spv(1, 2);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[ocl-wrkgroup-id] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, files, 2, ARG, 1, 0);

	if(!CTX.m_err)
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);

	printf("aclspv_compile: %d\n", (int)RET);

	if(RET != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[ocl-wrkgroup-id] compile failed: %d\n", (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[ocl-wrkgroup-id] invalid spir-v output\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	c_mode = s_count_op(spirv, count, (unsigned)SpvOpExecutionMode);

	printf("execution-mode=%u\n", c_mode);

	if(c_mode != 1) {
		fputs("[ocl-wrkgroup-id] LocalSize is missing or duplicated\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[ocl-wrkgroup-id] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
