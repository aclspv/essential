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

/** the OpenCL lane refuses projective explicit-Lod sampling. */
static const char* const s_lines[] = {
"#define AC(a) __attribute__((annotate(a)))\n",
"typedef unsigned int u32;\n",
"typedef int i32;\n",
"typedef float f32;\n",
"typedef i32 i32x2 __attribute__((ext_vector_type(2)));\n",
"typedef f32 f32x3 __attribute__((ext_vector_type(3)));\n",
"typedef AC(\"aclspv_img(1, 0, 0, 0, 0, 0, 0)\")\n",
"struct { f32 m_sampled[1][1]; } aclspv_img2d;\n",
"typedef AC(\"aclspv_sampler\") void* aclspv_sampler_t;\n",
"typedef AC(\"aclspv_sampled_img\")\n",
"struct { aclspv_img2d m_img; } aclspv_sampled_img2d;\n",
"aclspv_sampled_img2d aclspv_img_sampled(aclspv_img2d, aclspv_sampler_t);\n",
"f32x3 aclspv_img_sample_proj_explicit_lod(aclspv_sampled_img2d, f32x3, u32, ...);\n",
"AC(\"aclspv_execmodel(6)\")\n",
"AC(\"aclspv_wrkgroup_size(1,1,1)\")\n",
"void k(aclspv_img2d img, aclspv_sampler_t smp, AC(\"aclspv_storage_class(5)\") u32 *out) {\n",
"    f32x3 c = { 0.0f, 0.0f, 1.0f };\n",
"    f32x3 v = aclspv_img_sample_proj_explicit_lod(aclspv_img_sampled(img, smp), c, 0x2, 0.0f);\n",
"    out[0] = (u32)v[0];\n",
"}\n",
};
static char s_src[2048];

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
	usrcfg.m_mdl_mem = SpvMemoryModelOpenCL;
	usrcfg.m_mdl_addr = SpvAddressingModelPhysical64;

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[ocl-image-proj] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, files, 2, ARG, 1, 0);

	if(!CTX.m_err)
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);
	free(spirv);

	printf("aclspv_compile: %d\n", (int)RET);

	if(!RET) {
		fputs("[ocl-image-proj] a projective sampling instruction was emitted\n", stderr);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
