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

/** untyped pointer access chain + atomic:
 *
 *   aclspv_untyped_access_chain(base, index)
 *
 * the base carries a single-member carrier type; the access chain records the
 * selected data type, and the atomic lane recovers the pointee from it.
 * */
static const char* const s_lines[] = {
"typedef unsigned int u32;\n",
"typedef unsigned long u64;\n",
"typedef float f32;\n",
"typedef f32 __attribute__((ext_vector_type(2))) f32x2;\n",
"typedef f32 __attribute__((ext_vector_type(4))) f32x4;\n",
"typedef __attribute__((annotate(\"aclspv_img(1, 0, 0, 0, 0, 0, 0)\")))\n",
"struct { f32 m_sampled[1][1]; } aclspv_img2d;\n",
"typedef __attribute__((annotate(\"aclspv_sampler\")))\n",
"void* aclspv_sampler;\n",
"typedef __attribute__((annotate(\"aclspv_sampled_img\")))\n",
"struct { aclspv_img2d m_img; } aclspv_sampled_img2d;\n",
"f32x4 aclspv_img_sample_footprint_nv(\n",
"    aclspv_sampled_img2d, f32x2, f32x2, u32, u32);\n",
"aclspv_img2d aclspv_img_from_u_nv(u64);\n",
"u64 aclspv_img_to_u_nv(aclspv_img2d);\n",
"aclspv_sampled_img2d aclspv_img_sampled_from_u_nv(u64);\n",
"u64 aclspv_img_sampled_to_u_nv(aclspv_sampled_img2d);\n",
"void t_take_u64(u64 a, u64 b) {}\n",
"void t_take_img(aclspv_img2d a) {}\n",
"void t_take_si(aclspv_sampled_img2d a) {}\n",
"void aclspv_img_sampler_addressing_mode_nv(u32);\n",
"void t_nv(aclspv_sampled_img2d si, u64 h) {\n",
"    f32x2 c = { 0.0f, 0.0f };\n",
"    aclspv_img_sampler_addressing_mode_nv(64);\n",
"    aclspv_img_sample_footprint_nv(si, c, c, 0, 0);\n",
"    t_take_u64(aclspv_img_to_u_nv(aclspv_img_from_u_nv(h))\n",
"        , aclspv_img_sampled_to_u_nv(aclspv_img_sampled_from_u_nv(h)));\n",
"    t_take_img(aclspv_img_from_u_nv(h));\n",
"    t_take_si(aclspv_img_sampled_from_u_nv(h));\n",
"}\n",
};
static char s_src[4096];

static aclspv_bool_t s_vk_check(
		const char* ae2f_restrict c_name,
		ae2f_unused aclspv_bool_t c_require_enabled,
		ae2f_unused aclspv_usrcfg_vkext_client_t c_client
		) {
	(void)c_name;
	(void)c_require_enabled;
	(void)c_client;
	return 0;
}

static aclspv_bool_t s_vk_tryadd(
		const char* ae2f_restrict c_name,
		ae2f_unused aclspv_bool_t c_require_enabled,
		ae2f_unused aclspv_usrcfg_vkext_client_t c_client
		) {
	(void)c_name;
	(void)c_require_enabled;
	(void)c_client;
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
	usrcfg.m_flag0 = (ACLSPV_CTX_FLAG0_SYMBOL | ACLSPV_CTX_FLAG0_VENDOR_NV);
	usrcfg.m_mdl_mem = SpvMemoryModelOpenCL;
	usrcfg.m_mdl_addr = SpvAddressingModelPhysical64;
	usrcfg.m_vk_ext_req_check = s_vk_check;
	usrcfg.m_vk_ext_req_tryadd = s_vk_tryadd;

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[ocl-nv-img] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	if(!aclspv_add_extension_from_ctx(&CTX, "SPV_NV_shader_image_footprint")
			|| !aclspv_add_extension_from_ctx(&CTX, "SPV_NV_bindless_texture")
			|| !aclspv_add_capability_from_ctx(&CTX, SpvCapabilityImageFootprintNV)
			|| !aclspv_add_capability_from_ctx(&CTX, SpvCapabilityBindlessTextureNV)) {
		fputs("[ocl-nv-img] vendor declaration failed\n", stderr);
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
		fprintf(stderr, "[ocl-nv-img] compile failed: %d\n", (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!spirv || acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[ocl-nv-img] invalid spir-v output\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		const unsigned c_foot = acltest_spirv_count_op(
				spirv, count, 5283);
		const unsigned c_u2i = acltest_spirv_count_op(
				spirv, count, 5391);
		const unsigned c_i2u = acltest_spirv_count_op(
				spirv, count, 5393);
		const unsigned c_u2s = acltest_spirv_count_op(
				spirv, count, 5395);
		const unsigned c_s2u = acltest_spirv_count_op(
				spirv, count, 5396);

		printf("img-nv: foot=%u u2i=%u i2u=%u u2s=%u s2u=%u\n",
				c_foot, c_u2i, c_i2u, c_u2s, c_s2u);

		if(c_foot != 1 || c_u2i != 2 || c_i2u != 1
				|| c_u2s != 2 || c_s2u != 1) {
			fputs("[ocl-nv-img] an NV image instruction is missing\n", stderr);
			free(spirv);
			return EXIT_FAILURE;
		}
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[ocl-nv-img] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
