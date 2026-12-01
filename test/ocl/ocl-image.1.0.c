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

/** an OpenCL image type is not the Vulkan one.
 *
 * OpenCL fixes the sampled type to void, Sampled to 0, MS to 0 and Format to
 * Unknown, and requires an access qualifier.  The image is a Kernel argument
 * by value, not a descriptor binding.
 * */
static const char* const s_lines[] = {
"#define AC(a) __attribute__((annotate(a)))\n",
"typedef unsigned int u32;\n",
"typedef float f32;\n",
"typedef AC(\"aclspv_img(1, 0, 0, 0, 0, 0, 0)\")\n",
"struct { f32 m_sampled[1][1]; } aclspv_img2d;\n",
"typedef AC(\"aclspv_sampler\") void* aclspv_sampler_t;\n",
"u32 aclspv_img_query_format(aclspv_img2d);\n",
"u32 aclspv_img_query_order(aclspv_img2d);\n",
"AC(\"aclspv_execmodel(6)\")\n",
"AC(\"aclspv_wrkgroup_size(1,1,1)\")\n",
"void k(aclspv_img2d img, aclspv_sampler_t smp,\n",
"    AC(\"aclspv_storage_class(5)\") u32 *out) {\n",
"    out[0] = aclspv_img_query_format(img) + aclspv_img_query_order(img);\n",
"}\n",
};
static char s_src[4096];

static unsigned s_count_cap(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		unsigned		c_cap
		) {
	aclspv_wrdcount_t i = 5;
	unsigned n = 0;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return n;

		if((unsigned)(rd[i] & 0xffff) == (unsigned)SpvOpCapability
				&& wc >= 2 && (unsigned)rd[i + 1] == c_cap)
			++n;

		i += wc;
	}

	return n;
}

static aclspv_wrd_t s_type_id(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		unsigned		c_op
		) {
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return 0;

		if((unsigned)(rd[i] & 0xffff) == c_op && wc >= 2)
			return rd[i + 1];

		i += wc;
	}

	return 0;
}

int main(void) {
	struct CXUnsavedFile	files[2];
	const char*		ARG[] = {"main.c"};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	aclspv_compile_t	RET;
	aclspv_wrd_t		id_void;
	aclspv_wrdcount_t	i;
	int			found = 0;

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
		fputs("[ocl-image] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, files, 2, ARG, 1, 0);

	if(!CTX.m_err)
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);

	printf("aclspv_compile: %d\n", (int)RET);

	if(RET != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[ocl-image] compile failed: %d\n", (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_type_id(spirv, count, (unsigned)SpvOpTypeSampler)) {
		fputs("[ocl-image] OpTypeSampler is missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_count_cap(spirv, count, (unsigned)SpvCapabilityImageBasic)) {
		fputs("[ocl-image] ImageBasic is missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	id_void = s_type_id(spirv, count, (unsigned)SpvOpTypeVoid);

	for(i = 5; i < count;) {
		const unsigned wc = (unsigned)(spirv[i] >> 16);

		if(!wc || i + wc > count)
			break;

		if((unsigned)(spirv[i] & 0xffff) == (unsigned)SpvOpTypeImage) {
			found = 1;

			if(wc != 10
					|| spirv[i + 2] != id_void
					|| spirv[i + 3] != 1	/* 2D */
					|| spirv[i + 4] != 0	/* Depth */
					|| spirv[i + 5] != 0	/* Arrayed */
					|| spirv[i + 6] != 0	/* MS */
					|| spirv[i + 7] != 0	/* Sampled */
					|| spirv[i + 8] != 0	/* Unknown */
					|| spirv[i + 9] != 0) {	/* ReadOnly */
				fputs("[ocl-image] OpTypeImage is not the OpenCL shape\n", stderr);
				free(spirv);
				return EXIT_FAILURE;
			}
		}

		i += wc;
	}

	if(!found) {
		fputs("[ocl-image] OpTypeImage is missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[ocl-image] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
