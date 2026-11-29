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

/** SPV_EXT_shader_tile_image:
 *
 *   OpColorAttachmentReadEXT  (image [, sample])
 *   OpDepthAttachmentReadEXT       [, sample]
 *   OpStencilAttachmentReadEXT     [, sample]
 *
 * a tile image type uses Dim=TileImageDataEXT; the image type requires
 * TileImageColorReadAccessEXT, and the depth/stencil reads their own
 * capabilities. the `_sample` spellings carry the optional sample index.
 * */
static const char* const s_lines[] = {
"typedef unsigned int u32;\n",
"typedef float f32;\n",
"typedef f32 __attribute__((ext_vector_type(4))) f32x4;\n",
"typedef __attribute__((annotate(\"aclspv_img(4173, 0, 0, 0, 2, 0, -1)\")))\n",
"struct { f32 m_sampled[1][1]; } aclspv_img_tile;\n",
"f32x4 aclspv_img_color_attachment_read(aclspv_img_tile);\n",
"f32x4 aclspv_img_color_attachment_read_sample(aclspv_img_tile, u32);\n",
"f32 aclspv_img_depth_attachment_read(void);\n",
"f32 aclspv_img_depth_attachment_read_sample(u32);\n",
"u32 aclspv_img_stencil_attachment_read(void);\n",
"u32 aclspv_img_stencil_attachment_read_sample(u32);\n",
"__attribute__((annotate(\"aclspv_execmode0(7)\")))\n",
"__attribute__((annotate(\"aclspv_execmodel(4)\")))\n",
"void main_ext(\n",
"    __attribute__((annotate(\"aclspv_storage_class(0)\"))) aclspv_img_tile tile,\n",
"    __attribute__((annotate(\"aclspv_storage_class(3)\"))) f32x4* out\n",
") {\n",
"    f32x4 c0 = aclspv_img_color_attachment_read(tile);\n",
"    f32x4 c1 = aclspv_img_color_attachment_read_sample(tile, 0);\n",
"    f32 d0 = aclspv_img_depth_attachment_read();\n",
"    f32 d1 = aclspv_img_depth_attachment_read_sample(0);\n",
"    u32 s0 = aclspv_img_stencil_attachment_read();\n",
"    u32 s1 = aclspv_img_stencil_attachment_read_sample(0);\n",
"    *out = c0 + c1 + (f32x4){ d0 + d1, (f32)(s0 + s1), 0.0f, 0.0f };\n",
"}\n",
};
static char s_src[4096];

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
		fputs("[img-ext] init failed\n", stderr);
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
		fprintf(stderr, "[img-ext] compile failed: %d\n", (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!spirv || acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[img-ext] invalid spir-v output\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		const unsigned c_color = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpColorAttachmentReadEXT);
		const unsigned c_depth = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpDepthAttachmentReadEXT);
		const unsigned c_stencil = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpStencilAttachmentReadEXT);
		const unsigned c_img = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpTypeImage);
		const unsigned c_call = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpFunctionCall);

		printf("img-ext: color=%u depth=%u stencil=%u img=%u call=%u\n",
				c_color, c_depth, c_stencil, c_img, c_call);

		if(c_color != 2 || c_depth != 2 || c_stencil != 2
				|| c_img != 1 || c_call != 0) {
			fputs("[img-ext] the EXT attachment reads are not the expected shape\n", stderr);
			free(spirv);
			return EXIT_FAILURE;
		}
	}

	if(!s_has_capability(spirv, count
				, (unsigned)SpvCapabilityTileImageColorReadAccessEXT)
			|| !s_has_capability(spirv, count
				, (unsigned)SpvCapabilityTileImageDepthReadAccessEXT)
			|| !s_has_capability(spirv, count
				, (unsigned)SpvCapabilityTileImageStencilReadAccessEXT)) {
		fputs("[img-ext] a tile image capability is missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[img-ext] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
