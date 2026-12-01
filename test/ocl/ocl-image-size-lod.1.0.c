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

/** OpImageQuerySizeLod over 1D, 3D and arrayed 2D images. */
static const char* const s_lines[] = {
"#define AC(a) __attribute__((annotate(a)))\n",
"typedef unsigned int u32;\n",
"typedef u32 u32x3 __attribute__((ext_vector_type(3)));\n",
"typedef AC(\"aclspv_img(0, 0, 0, 0, 0, 0, 0)\")\n",
"struct { u32 m[1]; } img1d;\n",
"typedef AC(\"aclspv_img(2, 0, 0, 0, 0, 0, 0)\")\n",
"struct { u32 m[1][1][1]; } img3d;\n",
"typedef AC(\"aclspv_img(1, 0, 1, 0, 0, 0, 0)\")\n",
"struct { u32 m[1][1][1]; } img2da;\n",
"u32 aclspv_img_query_size_lod(img1d, u32) __attribute__((overloadable));\n",
"u32x3 aclspv_img_query_size_lod(img3d, u32) __attribute__((overloadable));\n",
"u32x3 aclspv_img_query_size_lod(img2da, u32) __attribute__((overloadable));\n",
"AC(\"aclspv_execmodel(6)\")\n",
"AC(\"aclspv_wrkgroup_size(1,1,1)\")\n",
"void k1(img1d img, AC(\"aclspv_storage_class(5)\") u32 *out) {\n",
"    out[0] = aclspv_img_query_size_lod(img, 0u);\n",
"}\n",
"AC(\"aclspv_execmodel(6)\")\n",
"AC(\"aclspv_wrkgroup_size(1,1,1)\")\n",
"void k3(img3d img, AC(\"aclspv_storage_class(5)\") u32 *out) {\n",
"    u32x3 s = aclspv_img_query_size_lod(img, 0u);\n",
"    out[0] = s[0] + s[1] + s[2];\n",
"}\n",
"AC(\"aclspv_execmodel(6)\")\n",
"AC(\"aclspv_wrkgroup_size(1,1,1)\")\n",
"void ka(img2da img, AC(\"aclspv_storage_class(5)\") u32 *out) {\n",
"    u32x3 s = aclspv_img_query_size_lod(img, 0u);\n",
"    out[0] = s[0] + s[1] + s[2];\n",
"}\n",
};
static char s_src[4096];

int main(void) {
	struct CXUnsavedFile	files[2];
	const char*		ARG[] = {"main.c"};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	aclspv_compile_t	RET;
	acltest_spirv_stats	stats;
	unsigned		c_size;
	unsigned		c_entry;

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
		fputs("[ocl-image-size-lod] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, files, 2, ARG, 1, 0);

	if(!CTX.m_err)
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);

	printf("aclspv_compile: %d\n", (int)RET);

	if(RET != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[ocl-image-size-lod] compile failed: %d\n", (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[ocl-image-size-lod] invalid spir-v output\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	c_size = acltest_spirv_count_op(
			spirv, count, (unsigned)SpvOpImageQuerySizeLod);
	c_entry = acltest_spirv_count_op(
			spirv, count, (unsigned)SpvOpEntryPoint);

	printf("query-size=%u entry=%u\n", c_size, c_entry);

	if(c_size != 3 || c_entry != 3) {
		fputs("[ocl-image-size-lod] the image dimension cases are wrong\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[ocl-image-size-lod] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
