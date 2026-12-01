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

/** OpenCL explicit-Lod sampling over 1D, 3D and arrayed 2D images. */
static const char* const s_lines[] = {
"#define AC(a) __attribute__((annotate(a)))\n",
"typedef unsigned int u32;\n",
"typedef float f32;\n",
"typedef f32 f32x3 __attribute__((ext_vector_type(3)));\n",
"typedef f32 f32x4 __attribute__((ext_vector_type(4)));\n",
"typedef AC(\"aclspv_img(0, 0, 0, 0, 0, 0, 0)\") struct { f32 m[1]; } img1d;\n",
"typedef AC(\"aclspv_img(2, 0, 0, 0, 0, 0, 0)\") struct { f32 m[1][1][1]; } img3d;\n",
"typedef AC(\"aclspv_img(1, 0, 1, 0, 0, 0, 0)\") struct { f32 m[1][1][1]; } img2da;\n",
"typedef AC(\"aclspv_sampler\") void* sampler_t;\n",
"typedef AC(\"aclspv_sampled_img\") struct { img1d m_img; } si1d;\n",
"typedef AC(\"aclspv_sampled_img\") struct { img3d m_img; } si3d;\n",
"typedef AC(\"aclspv_sampled_img\") struct { img2da m_img; } si2da;\n",
"si1d aclspv_img_sampled(img1d, sampler_t) __attribute__((overloadable));\n",
"si3d aclspv_img_sampled(img3d, sampler_t) __attribute__((overloadable));\n",
"si2da aclspv_img_sampled(img2da, sampler_t) __attribute__((overloadable));\n",
"f32x4 aclspv_img_sample_explicit_lod(si1d, f32, u32, ...) __attribute__((overloadable));\n",
"f32x4 aclspv_img_sample_explicit_lod(si3d, f32x3, u32, ...) __attribute__((overloadable));\n",
"f32x4 aclspv_img_sample_explicit_lod(si2da, f32x3, u32, ...) __attribute__((overloadable));\n",
"AC(\"aclspv_execmodel(6)\") AC(\"aclspv_wrkgroup_size(1,1,1)\")\n",
"void k1(img1d img, sampler_t smp, AC(\"aclspv_storage_class(5)\") u32 *out) {\n",
"    f32x4 v = aclspv_img_sample_explicit_lod(aclspv_img_sampled(img, smp), 0.0f, 0x2, 0.0f);\n",
"    out[0] = (u32)v[0];\n",
"}\n",
"AC(\"aclspv_execmodel(6)\") AC(\"aclspv_wrkgroup_size(1,1,1)\")\n",
"void k3(img3d img, sampler_t smp, AC(\"aclspv_storage_class(5)\") u32 *out) {\n",
"    f32x3 c = { 0.0f, 0.0f, 0.0f };\n",
"    f32x4 v = aclspv_img_sample_explicit_lod(aclspv_img_sampled(img, smp), c, 0x2, 0.0f);\n",
"    out[0] = (u32)v[0];\n",
"}\n",
"AC(\"aclspv_execmodel(6)\") AC(\"aclspv_wrkgroup_size(1,1,1)\")\n",
"void ka(img2da img, sampler_t smp, AC(\"aclspv_storage_class(5)\") u32 *out) {\n",
"    f32x3 c = { 0.0f, 0.0f, 0.0f };\n",
"    f32x4 v = aclspv_img_sample_explicit_lod(aclspv_img_sampled(img, smp), c, 0x2, 0.0f);\n",
"    out[0] = (u32)v[0];\n",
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
		fputs("[ocl-sampled-dim] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, files, 2, ARG, 1, 0);

	if(!CTX.m_err)
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);

	printf("aclspv_compile: %d\n", (int)RET);

	if(RET != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[ocl-sampled-dim] compile failed: %d\n", (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[ocl-sampled-dim] invalid spir-v output\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	c_read = acltest_spirv_count_op(
			spirv, count, (unsigned)SpvOpTypeSampledImage);
	c_write = acltest_spirv_count_op(
			spirv, count, (unsigned)SpvOpSampledImage);
	c_size = acltest_spirv_count_op(
			spirv, count, (unsigned)SpvOpImageSampleExplicitLod);

	printf("sampled-type=%u sampled=%u sample=%u\n"
			, c_read, c_write, c_size);

	if(c_read != 3 || c_write != 3 || c_size != 3) {
		fputs("[ocl-sampled-dim] the dimension sampling cases are missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[ocl-sampled-dim] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
