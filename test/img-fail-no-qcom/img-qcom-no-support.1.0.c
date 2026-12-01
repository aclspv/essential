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

/** QCOM is a VENDOR lane, like AMD's and Intel's.
 *
 * this test is registered only when the build was NOT configured with
 * `ACLSPV_SUPPORT_QCOM`, and it proves the guard: the QCOM builtin names are
 * not in the image table, so declaring one and calling it is refused as an
 * unknown builtin — no `SpvOpImage*QCOM` word can reach the module, and the
 * `aclspv_qcom_*` annotations decorate nothing either.
 * */
static const char* const s_lines[] = {
"typedef unsigned int u32;\n",
"typedef int i32;\n",
"typedef float f32;\n",
"typedef f32 __attribute__((ext_vector_type(2))) f32x2;\n",
"typedef f32 __attribute__((ext_vector_type(4))) f32x4;\n",
"typedef __attribute__((annotate(\"aclspv_img(1, 0, 0, 0, 1, 0, -1)\")))\n",
"struct { f32 m_sampled[1][1]; } aclspv_img2d;\n",
"typedef __attribute__((annotate(\"aclspv_sampled_img\")))\n",
"struct { aclspv_img2d m_img; } aclspv_sampled_img2d;\n",
"__attribute__((annotate(\"aclspv_qcom_weight_texture\")))\n",
"struct s_qcom_weights { f32x4 m_w; };\n",
"typedef __attribute__((annotate(\"aclspv_qcom_blk_match_texture\")))\n",
"struct { aclspv_img2d m_img; } aclspv_img_qcom_marker;\n",
"f32x4 aclspv_img_box_filter_qcom(aclspv_sampled_img2d, f32x2, f32x2);\n",
"f32x4 aclspv_img_vector_read_qcom(aclspv_sampled_img2d, f32x2, i32, u32);\n",
"void t_qcom(aclspv_sampled_img2d si) {\n",
"    f32x2 c = { 0.0f, 0.0f };\n",
"    f32x4 v = aclspv_img_box_filter_qcom(si, c, c);\n",
"    v += aclspv_img_vector_read_qcom(si, c, 0, 0);\n",
"    (void)v;\n",
"}\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1, 1, 1)\")))\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"void t_main(void) {}\n",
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
		fputs("[img-qcom-no-support] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	/** the vendor extension is declared here on purpose: the rejection must
	 * come from the compiler not knowing the builtin at all, not from a
	 * missing caller declaration. */
	if(!aclspv_add_extension_from_ctx(&CTX, "SPV_QCOM_image_processing")
			|| !aclspv_add_capability_from_ctx(
				&CTX, SpvCapabilityTextureBoxFilterQCOM)) {
		fputs("[img-qcom-no-support] vendor declaration failed\n", stderr);
		aclspv_fini_ctx(&CTX);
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
		fputs("[img-qcom-no-support] a QCOM builtin was accepted "
				"without ACLSPV_SUPPORT_QCOM\n", stderr);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
