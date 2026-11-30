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

/** SPV_QCOM_image_processing / SPV_QCOM_image_processing2:
 *
 *   WeightTextureQCOM       (4487) on the weights source
 *   BlockMatchTextureQCOM   (4488) on the target/reference image
 *   BlockMatchSamplerQCOM   (4499) on the sampler
 *
 * the markers are read from a typedef or a parameter, whichever carries them.
 * */
static const char* const s_lines[] = {
"typedef unsigned int u32;\n",
"typedef float f32;\n",
"typedef f32 __attribute__((ext_vector_type(2))) f32x2;\n",
"typedef f32 __attribute__((ext_vector_type(4))) f32x4;\n",
"struct s_qcom_bm_img { f32 m_sampled[1][1]; }\n",
"    __attribute__((annotate(\"aclspv_img(1, 0, 0, 0, 1, 0, -1)\")))\n",
"    __attribute__((annotate(\"aclspv_qcom_blk_match_texture\")));\n",
"struct s_qcom_weights { f32x4 m_w; }\n",
"    __attribute__((annotate(\"aclspv_qcom_weight_texture\")));\n",
"typedef __attribute__((annotate(\"aclspv_sampled_img\")))\n",
"struct { struct s_qcom_bm_img m_img; } sampled_qcom_bm;\n",
"sampled_qcom_bm aclspv_img_sampled(struct s_qcom_bm_img, void*);\n",
"f32x4 aclspv_img_sample_weighted_qcom(sampled_qcom_bm, f32x2, f32x4);\n",
"f32x4 aclspv_img_box_filter_qcom(sampled_qcom_bm, f32x2, f32x2);\n",
"f32 aclspv_img_block_match_ssd_qcom(\n",
"    sampled_qcom_bm, f32x2, sampled_qcom_bm, f32x2, f32x2);\n",
"f32 aclspv_img_block_match_sad_qcom(\n",
"    sampled_qcom_bm, f32x2, sampled_qcom_bm, f32x2, f32x2);\n",
"f32x4 aclspv_img_block_match_window_ssd_qcom(\n",
"    sampled_qcom_bm, f32x2, sampled_qcom_bm, f32x2, f32x2);\n",
"f32x4 aclspv_img_block_match_window_sad_qcom(\n",
"    sampled_qcom_bm, f32x2, sampled_qcom_bm, f32x2, f32x2);\n",
"f32x4 aclspv_img_block_match_gather_ssd_qcom(\n",
"    sampled_qcom_bm, f32x2, sampled_qcom_bm, f32x2, f32x2);\n",
"f32x4 aclspv_img_block_match_gather_sad_qcom(\n",
"    sampled_qcom_bm, f32x2, sampled_qcom_bm, f32x2, f32x2);\n",
"__attribute__((annotate(\"aclspv_execmode0(7)\")))\n",
"__attribute__((annotate(\"aclspv_execmodel(4)\")))\n",
"void main_decor(\n",
"    __attribute__((annotate(\"aclspv_storage_class(0)\"))) struct s_qcom_bm_img bm_img,\n",
"    __attribute__((annotate(\"aclspv_storage_class(0)\")))\n",
"    __attribute__((annotate(\"aclspv_sampler\")))\n",
"    __attribute__((annotate(\"aclspv_qcom_blk_match_sampler\"))) void* bm_smp,\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) struct s_qcom_weights* w,\n",
"    __attribute__((annotate(\"aclspv_storage_class(3)\"))) f32x4* out\n",
") {\n",
"    f32x2 c = { 0.0f, 0.0f };\n",
"    aclspv_img_sample_weighted_qcom(\n",
"        aclspv_img_sampled(bm_img, bm_smp), c, w->m_w);\n",
"    aclspv_img_box_filter_qcom(\n",
"        aclspv_img_sampled(bm_img, bm_smp), c, c);\n",
"    aclspv_img_block_match_ssd_qcom(\n",
"        aclspv_img_sampled(bm_img, bm_smp), c,\n",
"        aclspv_img_sampled(bm_img, bm_smp), c, c);\n",
"    aclspv_img_block_match_sad_qcom(\n",
"        aclspv_img_sampled(bm_img, bm_smp), c,\n",
"        aclspv_img_sampled(bm_img, bm_smp), c, c);\n",
"    aclspv_img_block_match_window_ssd_qcom(\n",
"        aclspv_img_sampled(bm_img, bm_smp), c,\n",
"        aclspv_img_sampled(bm_img, bm_smp), c, c);\n",
"    aclspv_img_block_match_window_sad_qcom(\n",
"        aclspv_img_sampled(bm_img, bm_smp), c,\n",
"        aclspv_img_sampled(bm_img, bm_smp), c, c);\n",
"    aclspv_img_block_match_gather_ssd_qcom(\n",
"        aclspv_img_sampled(bm_img, bm_smp), c,\n",
"        aclspv_img_sampled(bm_img, bm_smp), c, c);\n",
"    aclspv_img_block_match_gather_sad_qcom(\n",
"        aclspv_img_sampled(bm_img, bm_smp), c,\n",
"        aclspv_img_sampled(bm_img, bm_smp), c, c);\n",
"    *out = w->m_w;\n",
"}\n",
};
static char s_src[4096];

static unsigned s_count_decor(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		unsigned		c_decor
		) {
	aclspv_wrdcount_t	i = 5;
	unsigned		n = 0;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return 0;

		if((unsigned)(rd[i] & 0xffff) == (unsigned)SpvOpDecorate
				&& wc >= 3 && rd[i + 2] == (aclspv_wrd_t)c_decor)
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
	usrcfg.m_flag0 = (ACLSPV_CTX_FLAG0_SYMBOL | ACLSPV_CTX_FLAG0_VENDOR_QCOM);
	usrcfg.m_mdl_mem = SpvMemoryModelGLSL450;
	usrcfg.m_ver_spv = aclspv_ver_spv(1, 4);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[img-qcom-decor] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	if(!aclspv_add_extension_from_ctx(&CTX, "SPV_QCOM_image_processing")
			|| !aclspv_add_extension_from_ctx(&CTX, "SPV_QCOM_image_processing2")
			|| !aclspv_add_capability_from_ctx(&CTX, SpvCapabilityTextureSampleWeightedQCOM)
			|| !aclspv_add_capability_from_ctx(&CTX, SpvCapabilityTextureBoxFilterQCOM)
			|| !aclspv_add_capability_from_ctx(&CTX, SpvCapabilityTextureBlockMatchQCOM)
			|| !aclspv_add_capability_from_ctx(&CTX, SpvCapabilityTextureBlockMatch2QCOM)) {
		fputs("[img-qcom-decor] vendor declaration failed\n", stderr);
		aclspv_fini_ctx(&CTX);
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
		fprintf(stderr, "[img-qcom-decor] compile failed: %d\n", (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!spirv || acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[img-qcom-decor] invalid spir-v output\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		const unsigned c_img = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpTypeImage);
		const unsigned c_smp = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpTypeSampler);
		const unsigned c_weight = s_count_decor(
				spirv, count, (unsigned)SpvDecorationWeightTextureQCOM);
		const unsigned c_bmtex = s_count_decor(
				spirv, count, (unsigned)SpvDecorationBlockMatchTextureQCOM);
		const unsigned c_bmsmp = s_count_decor(
				spirv, count, (unsigned)SpvDecorationBlockMatchSamplerQCOM);

		printf("img-qcom-decor: img=%u smp=%u weight=%u bmtex=%u bmsmp=%u\n",
				c_img, c_smp, c_weight, c_bmtex, c_bmsmp);

		if(c_img != 1 || c_smp != 1
				|| c_weight != 2 || c_bmtex != 1 || c_bmsmp != 1) {
			fputs("[img-qcom-decor] a QCOM decoration is missing\n", stderr);
			free(spirv);
			return EXIT_FAILURE;
		}
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[img-qcom-decor] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
