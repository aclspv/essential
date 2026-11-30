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

/** OpUntypedImageTexelPointerEXT:
 *
 *   aclspv_img_untyped_texel_pointer_ext(image, coord, sample)
 *
 * the result is an OpTypeUntypedPointerKHR in the Image storage class; the
 * instruction also carries the image type as an explicit operand.
 * */
static const char* const s_lines[] = {
"typedef unsigned int u32;\n",
"typedef int i32;\n",
"typedef i32 __attribute__((ext_vector_type(2))) i32x2;\n",
"struct s_uimg { u32 m_sampled[1][1]; }\n",
"    __attribute__((annotate(\"aclspv_img(1, 0, 0, 0, 2, 0, -1)\")))\n",
"    __attribute__((annotate(\"aclspv_untyped_ptr(0)\")));\n",
"struct s_uimg aclspv_img_untyped_texel_pointer_ext(struct s_uimg, i32x2, u32);\n",
"u32 aclspv_atom_add(struct s_uimg, u32, u32, u32) __attribute__((overloadable));\n",
"__attribute__((annotate(\"aclspv_execmode0(7)\")))\n",
"__attribute__((annotate(\"aclspv_execmodel(4)\")))\n",
"void main_texel(\n",
"    __attribute__((annotate(\"aclspv_storage_class(0)\"))) struct s_uimg img,\n",
"    __attribute__((annotate(\"aclspv_storage_class(3)\"))) u32* out\n",
") {\n",
"    i32x2 t = { 0, 0 };\n",
"    *out = aclspv_atom_add(\n",
"        aclspv_img_untyped_texel_pointer_ext(img, t, 0), 2, 0x108, 1);\n",
"}\n",
};
static char s_src[4096];

static aclspv_bool_t s_vk_check(
		const char* ae2f_restrict c_name,
		ae2f_unused aclspv_bool_t c_require_enabled,
		ae2f_unused aclspv_usrcfg_vkext_client_t c_client
		) {
	(void)c_require_enabled;
	(void)c_client;
	return (aclspv_bool_t)(
			strcmp(c_name, "VK_KHR_shader_untyped_pointers") != 0);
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
	usrcfg.m_flag0 = ACLSPV_CTX_FLAG0_SYMBOL;
	usrcfg.m_mdl_mem = SpvMemoryModelGLSL450;
	usrcfg.m_ver_spv = aclspv_ver_spv(1, 4);
	usrcfg.m_ver_vk = aclspv_ver_vk2(1, 0);
	usrcfg.m_vk_ext_req_check = s_vk_check;
	usrcfg.m_vk_ext_req_tryadd = s_vk_tryadd;

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[img-untyped-texel-pointer] init failed\n", stderr);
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
		fprintf(stderr, "[img-untyped-texel-pointer] compile failed: %d\n", (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!spirv || acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[img-untyped-texel-pointer] invalid spir-v output\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		const unsigned c_ptr = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpUntypedImageTexelPointerEXT);
		const unsigned c_ty = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpTypeUntypedPointerKHR);
		const unsigned c_var = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpUntypedVariableKHR);
		const unsigned c_img = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpTypeImage);
		const unsigned c_atom = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpAtomicIAdd);

		printf("img-untyped-texel-pointer: ptr=%u ty=%u var=%u img=%u atom=%u\n", c_ptr, c_ty, c_var, c_img, c_atom);

		if(c_ptr != 1 || c_ty != 2 || c_var != 1 || c_img != 1 || c_atom != 1) {
			fputs("[img-untyped-texel-pointer] the untyped texel pointer is missing\n", stderr);
			free(spirv);
			return EXIT_FAILURE;
		}
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[img-untyped-texel-pointer] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
