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

/** OpenCL float math uses OpenCL.std, not GLSL.std.450.
 *
 * the spelling and the operation are the same, but the instruction numbers
 * and the extinst set are the OpenCL ones.  The module must import
 * OpenCL.std and name its Sin/Cos, never the GLSL equivalents.
 * */
static const char* const s_lines[] = {
"typedef float f32;\n",
"f32 k_math(__attribute__((annotate(\"aclspv_storage_class(5)\"))) f32 *p) {\n",
"    return __builtin_sinf(*p) + __builtin_cosf(*p);\n",
"}\n",
};
static char s_src[2048];

static aclspv_wrd_t s_extinst_id(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		const char*		c_name
		) {
	aclspv_wrdcount_t i = 5;
	const size_t N = strlen(c_name) + 1;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return 0;

		if((unsigned)(rd[i] & 0xffff) == (unsigned)SpvOpExtInstImport
				&& wc >= 3
				&& (wc - 2) * sizeof(aclspv_wrd_t) >= N
				&& !strcmp((const char*)&rd[i + 2], c_name))
			return rd[i + 1];

		i += wc;
	}

	return 0;
}

static unsigned s_count_set_inst(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		aclspv_wrd_t		c_set,
		unsigned		c_inst
		) {
	aclspv_wrdcount_t i = 5;
	unsigned n = 0;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return n;

		if((unsigned)(rd[i] & 0xffff) == (unsigned)SpvOpExtInst
				&& wc >= 6
				&& rd[i + 3] == c_set
				&& (unsigned)rd[i + 4] == c_inst)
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
	aclspv_wrd_t		set_ocl;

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

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[ocl-math] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, files, 2, ARG, 1, 0);

	if(!CTX.m_err)
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);

	printf("aclspv_compile: %d\n", (int)RET);

	if(RET != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[ocl-math] compile failed: %d\n", (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	set_ocl = s_extinst_id(spirv, count, "OpenCL.std");

	if(!set_ocl) {
		fputs("[ocl-math] OpenCL.std was not imported\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(s_extinst_id(spirv, count, "GLSL.std.450")) {
		fputs("[ocl-math] GLSL.std.450 was imported in the OpenCL lane\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(s_count_set_inst(spirv, count, set_ocl, 57) != 1
			|| s_count_set_inst(spirv, count, set_ocl, 14) != 1) {
		fputs("[ocl-math] OpenCL.std Sin/Cos are missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[ocl-math] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
