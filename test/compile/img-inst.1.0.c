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

/** the image instructions:
 *
 *   OpSampledImage / OpImage
 *   OpImageSampleImplicitLod / ExplicitLod
 *   OpImageFetch / Gather
 *   OpImageRead / Write
 *   OpImageQueryLevels / Size
 *
 * the mask is a literal word between the fixed and the optional operands; this
 * case uses None and Lod. a storage image with an Unknown format also demands
 * the two read/write-without-format capabilities.
 * */
static const char* const s_lines[] = {
"typedef unsigned int u32;\n",
"typedef int i32;\n",
"typedef float f32;\n",
"typedef f32 __attribute__((ext_vector_type(2))) f32x2;\n",
"typedef f32 __attribute__((ext_vector_type(4))) f32x4;\n",
"typedef i32 __attribute__((ext_vector_type(2))) i32x2;\n",
"typedef u32 __attribute__((ext_vector_type(2))) u32x2;\n",
"\n",
"typedef __attribute__((annotate(\"aclspv_img(1, 0, 0, 0, 1, 0, -1)\")))\n",
"struct { f32 m_sampled[1][1]; } aclspv_img2d;\n",
"typedef __attribute__((annotate(\"aclspv_img(1, 0, 0, 0, 2, 0, -1)\")))\n",
"struct { f32 m_sampled[1][1]; } aclspv_img2d_u;\n",
"typedef __attribute__((annotate(\"aclspv_sampler\")))\n",
"void* aclspv_sampler;\n",
"typedef __attribute__((annotate(\"aclspv_sampled_img\")))\n",
"struct { aclspv_img2d m_img; } aclspv_sampled_img2d;\n",
"\n",
"aclspv_sampled_img2d aclspv_img_sampled(aclspv_img2d, aclspv_sampler);\n",
"f32x4 aclspv_img_sample_implicit_lod(aclspv_sampled_img2d, f32x2, u32, ...);\n",
"f32x4 aclspv_img_sample_explicit_lod(aclspv_sampled_img2d, f32x2, u32, ...);\n",
"f32x4 aclspv_img_fetch(aclspv_img2d, i32x2, u32, ...);\n",
"f32x4 aclspv_img_gather(aclspv_sampled_img2d, f32x2, i32, u32, ...);\n",
"f32x4 aclspv_img_read(aclspv_img2d_u, i32x2, u32, ...);\n",
"void aclspv_img_write(aclspv_img2d_u, i32x2, f32x4, u32, ...);\n",
"u32 aclspv_img_query_levels(aclspv_img2d);\n",
"u32x2 aclspv_img_query_size(aclspv_img2d_u);\n",
"\n",
"__attribute__((annotate(\"aclspv_execmode0(7)\")))\n",
"__attribute__((annotate(\"aclspv_execmodel(4)\")))\n",
"void main_img(\n",
"    __attribute__((annotate(\"aclspv_storage_class(0)\"))) aclspv_img2d img,\n",
"    __attribute__((annotate(\"aclspv_storage_class(0)\"))) aclspv_img2d_u simg,\n",
"    __attribute__((annotate(\"aclspv_storage_class(0)\"))) aclspv_sampler smp,\n",
"    __attribute__((annotate(\"aclspv_storage_class(0)\"))) aclspv_sampled_img2d comb,\n",
"    __attribute__((annotate(\"aclspv_storage_class(0)\"))) aclspv_img2d texs[4],\n",
"    __attribute__((annotate(\"aclspv_storage_class(3)\"))) f32x4* out\n",
") {\n",
"    f32x2 coord = { 0.0f, 0.0f };\n",
"    i32x2 icoord = { 0, 0 };\n",
"    f32x4 c0 = aclspv_img_sample_implicit_lod(comb, coord, 0);\n",
"    f32x4 c1 = aclspv_img_sample_implicit_lod(\n",
"        aclspv_img_sampled(img, smp), coord, 0);\n",
"    f32x4 c2 = aclspv_img_sample_explicit_lod(comb, coord, 2, 0.0f);\n",
"    f32x4 c3 = aclspv_img_fetch(img, icoord, 0);\n",
"    f32x4 c4 = aclspv_img_gather(comb, coord, 0, 0);\n",
"    f32x4 c5 = aclspv_img_read(simg, icoord, 0);\n",
"    aclspv_img_write(simg, icoord, c0, 0);\n",
"    u32 lv = aclspv_img_query_levels(img);\n",
"    u32x2 sz = aclspv_img_query_size(simg);\n",
"    *out = c0 + c1 + c2 + c3 + c4 + c5\n",
"        + (f32x4){ (f32)lv, (f32)sz[0], 0.0f, 0.0f };\n",
"}\n",
};
static char s_src[8192];

static int s_has_capability(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		unsigned		c_cap
		) {
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return 0;

		if((unsigned)(rd[i] & 0xffff) == (unsigned)SpvOpCapability
				&& wc == 2 && rd[i + 1] == (aclspv_wrd_t)c_cap)
			return 1;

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
		fputs("[img-inst] init failed\n", stderr);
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
		fprintf(stderr, "[img-inst] compile failed: %d\n", (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!spirv) {
		fputs("[img-inst] compile produced no spir-v\n", stderr);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[img-inst] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		const unsigned c_si = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpSampledImage);
		const unsigned c_imp = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpImageSampleImplicitLod);
		const unsigned c_exp = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpImageSampleExplicitLod);
		const unsigned c_fetch = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpImageFetch);
		const unsigned c_gather = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpImageGather);
		const unsigned c_read = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpImageRead);
		const unsigned c_write = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpImageWrite);
		const unsigned c_lv = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpImageQueryLevels);
		const unsigned c_sz = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpImageQuerySize);
		const unsigned c_call = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpFunctionCall);

		printf("img-inst: si=%u imp=%u exp=%u fetch=%u gather=%u read=%u write=%u lv=%u sz=%u call=%u\n",
				c_si, c_imp, c_exp, c_fetch, c_gather
				, c_read, c_write, c_lv, c_sz, c_call);

		if(c_si != 1 || c_imp != 2 || c_exp != 1 || c_fetch != 1
				|| c_gather != 1 || c_read != 1 || c_write != 1
				|| c_lv != 1 || c_sz != 1 || c_call != 0) {
			fputs("[img-inst] the image instructions are not the expected shape\n", stderr);
			free(spirv);
			return EXIT_FAILURE;
		}
	}

	if(!s_has_capability(spirv, count, (unsigned)SpvCapabilityShader)
			|| !s_has_capability(spirv, count, (unsigned)SpvCapabilityImageQuery)
			|| !s_has_capability(spirv, count
				, (unsigned)SpvCapabilityStorageImageReadWithoutFormat)
			|| !s_has_capability(spirv, count
				, (unsigned)SpvCapabilityStorageImageWriteWithoutFormat)) {
		fputs("[img-inst] a required capability is missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[img-inst] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
