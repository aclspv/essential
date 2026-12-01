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

/** an opaque type has no C size: `sizeof` is the -1 sentinel, as a signed
 * i32. every other `sizeof` is still unsupported. */
static const char* const s_lines[] = {
"typedef int i32;\n",
"typedef float f32;\n",
"typedef __attribute__((annotate(\"aclspv_img(1, 0, 0, 0, 1, 0, -1)\")))\n",
"struct { f32 m_sampled[1][1]; } aclspv_img2d;\n",
"i32 t_size(void) {\n",
"    return (i32)sizeof(aclspv_img2d);\n",
"}\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1, 1, 1)\")))\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"void t_main(void) {}\n",
};
static char s_src[2048];

/** number of OpConstant instructions carrying `c_val`. */
static unsigned s_count_const(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		aclspv_wrd_t		c_val
		) {
	aclspv_wrdcount_t i = 5;
	unsigned n = 0;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			break;

		if((unsigned)(rd[i] & 0xffff) == (unsigned)SpvOpConstant
				&& wc >= 4 && rd[i + 3] == c_val)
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
	acltest_spirv_stats	stats;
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
	usrcfg.m_flag0 = ACLSPV_CTX_FLAG0_SYMBOL;
	usrcfg.m_mdl_mem = SpvMemoryModelGLSL450;

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[img-sizeof] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, files, 2, ARG, 1, 0);

	if(!CTX.m_err)
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);

	printf("aclspv_compile: %d\n", (int)RET);
	printf("output spirv: %p, %u\n", (void*)spirv, count);

	if(RET != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[img-sizeof] compile failed: %d\n", (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!spirv || acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[img-sizeof] invalid spir-v output\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		const unsigned c_minus1 = s_count_const(
				spirv, count, (aclspv_wrd_t)0xFFFFFFFFu);

		printf("img-sizeof: minus1=%u\n", c_minus1);

		if(!c_minus1) {
			fputs("[img-sizeof] sizeof(opaque) did not yield -1\n", stderr);
			free(spirv);
			return EXIT_FAILURE;
		}
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[img-sizeof] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
