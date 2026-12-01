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
"typedef int i32;\n",
"typedef float f32;\n",
"typedef f32 __attribute__((ext_vector_type(2))) f32x2;\n",
"typedef f32 __attribute__((ext_vector_type(4))) f32x4;\n",
"typedef __attribute__((annotate(\"aclspv_img(1, 0, 0, 0, 0, 0, 0)\")))\n",
"struct { f32 m_sampled[1][1]; } aclspv_img2d;\n",
"typedef __attribute__((annotate(\"aclspv_img(1, 0, 0, 0, 0, 0, 2)\")))\n",
"struct { f32 m_sampled[1][1]; } aclspv_img2d_storage;\n",
"typedef __attribute__((annotate(\"aclspv_sampled_img\")))\n",
"struct { aclspv_img2d m_img; } aclspv_sampled_img2d;\n",
"f32x4 aclspv_img_vector_read_qcom(aclspv_sampled_img2d, f32x2, i32, u32);\n",
"void aclspv_img_vector_write_qcom(\n",
"    aclspv_img2d_storage, f32x2, u32, u32, f32x4, f32x4);\n",
"f32x4 aclspv_img_gather_qcom(\n",
"    aclspv_sampled_img2d, f32x2, i32, i32, u32);\n",
"void t_qcom_vector(aclspv_sampled_img2d si, aclspv_img2d_storage simg) {\n",
"    f32x2 c = { 0.0f, 0.0f };\n",
"    f32x4 v = { 0.0f, 0.0f, 0.0f, 0.0f };\n",
"    aclspv_img_vector_read_qcom(si, c, 0, 0);\n",
"    aclspv_img_vector_write_qcom(simg, c, 0, 1, v, v);\n",
"    aclspv_img_gather_qcom(si, c, 0, 0, 0);\n",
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
	usrcfg.m_flag0 = (ACLSPV_CTX_FLAG0_SYMBOL | ACLSPV_CTX_FLAG0_VENDOR_QCOM);
	usrcfg.m_mdl_mem = SpvMemoryModelOpenCL;
	usrcfg.m_mdl_addr = SpvAddressingModelPhysical64;
	usrcfg.m_vk_ext_req_check = s_vk_check;
	usrcfg.m_vk_ext_req_tryadd = s_vk_tryadd;

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[ocl-qcom-vector] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	if(!aclspv_add_extension_from_ctx(&CTX, "SPV_QCOM_image_processing3")
			|| !aclspv_add_extension_from_ctx(&CTX, "SPV_QCOM_image_vector_read_write")
			|| !aclspv_add_capability_from_ctx(&CTX, (enum SpvCapability_)4509)
			|| !aclspv_add_capability_from_ctx(&CTX, SpvCapabilityImageGatherLinearQCOM)) {
		fputs("[ocl-qcom-vector] vendor declaration failed\n", stderr);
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
		fprintf(stderr, "[ocl-qcom-vector] compile failed: %d\n", (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!spirv || acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[ocl-qcom-vector] invalid spir-v output\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		const unsigned c_vread = acltest_spirv_count_op(
				spirv, count, 4537);
		const unsigned c_vwrite = acltest_spirv_count_op(
				spirv, count, 4538);
		const unsigned c_gather = acltest_spirv_count_op(
				spirv, count, 4545);

		printf("img-qcom-vector: read=%u write=%u gather=%u\n",
				c_vread, c_vwrite, c_gather);

		if(c_vread != 1 || c_vwrite != 1 || c_gather != 1) {
			fputs("[ocl-qcom-vector] a QCOM vector instruction is missing\n", stderr);
			free(spirv);
			return EXIT_FAILURE;
		}
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[ocl-qcom-vector] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
