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

/** OpenCL image I/O: read, write and the size query over one read-write
 * image. */
static const char* const s_lines[] = {
"#define AC(a) __attribute__((annotate(a)))\n",
"typedef unsigned int u32;\n",
"typedef int i32;\n",
"typedef i32 i32x2 __attribute__((ext_vector_type(2)));\n",
"typedef u32 u32x2 __attribute__((ext_vector_type(2)));\n",
"typedef u32 u32x4 __attribute__((ext_vector_type(4)));\n",
"typedef AC(\"aclspv_img(1, 0, 0, 0, 0, 0, 2)\")\n",
"struct { u32 m_sampled[1][1]; } aclspv_img2d;\n",
"u32x4 aclspv_img_read(aclspv_img2d, i32x2, u32, ...);\n",
"void aclspv_img_write(aclspv_img2d, i32x2, u32x4, u32, ...);\n",
"u32x2 aclspv_img_query_size(aclspv_img2d);\n",
"u32 aclspv_img_query_levels(aclspv_img2d);\n",
"AC(\"aclspv_execmodel(6)\")\n",
"AC(\"aclspv_wrkgroup_size(1,1,1)\")\n",
"void k(aclspv_img2d img,\n",
"    AC(\"aclspv_storage_class(5)\") u32 *out) {\n",
"    i32x2 c = { 0, 0 };\n",
"    u32x4 v = aclspv_img_read(img, c, 0x1000);\n",
"    aclspv_img_write(img, c, v, 0x2000);\n",
"    u32x2 sz = aclspv_img_query_size(img);\n",
"    u32 lv = aclspv_img_query_levels(img);\n",
"    out[0] = v[0] + sz[0] + lv;\n",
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
	unsigned		c_read;
	unsigned		c_write;
	unsigned		c_size;
	unsigned		c_levels;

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
	usrcfg.m_ver_ocl = aclspv_ver_ocl2(2, 0);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[ocl-image-io] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, files, 2, ARG, 1, 0);

	if(!CTX.m_err)
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);

	printf("aclspv_compile: %d\n", (int)RET);

	if(RET != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[ocl-image-io] compile failed: %d\n", (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[ocl-image-io] invalid spir-v output\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	c_read = acltest_spirv_count_op(
			spirv, count, (unsigned)SpvOpImageRead);
	c_write = acltest_spirv_count_op(
			spirv, count, (unsigned)SpvOpImageWrite);
	c_size = acltest_spirv_count_op(
			spirv, count, (unsigned)SpvOpImageQuerySize);
	c_levels = acltest_spirv_count_op(
			spirv, count, (unsigned)SpvOpImageQueryLevels);

	printf("read=%u write=%u size=%u levels=%u\n"
			, c_read, c_write, c_size, c_levels);

	if(c_read != 1 || c_write != 1 || c_size != 1 || c_levels != 1) {
		fputs("[ocl-image-io] the image I/O instructions are missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[ocl-image-io] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
