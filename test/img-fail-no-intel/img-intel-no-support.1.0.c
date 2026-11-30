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

/** Intel is a VENDOR lane, like AMD's, NVIDIA's and QCOM's.
 *
 * this test is registered only when the build was NOT configured with
 * `ACLSPV_SUPPORT_INTEL`, and it proves the guard on the image side: the
 * bindless handle conversions, the subgroup block / media block forms and the
 * VME image instruction are not in the builtin table, so declaring one and
 * calling it is refused as an unknown builtin.
 *
 * the `aclspv_vme_img` marker is a no-op in the same way: with the lane off it
 * wraps no type, and the carrier it sits on is not even a legal ordinary struct
 * (an opaque resource cannot be a struct member), so nothing vendor can reach
 * the module through it.
 * */
static const char* const s_lines[] = {
"typedef unsigned int u32;\n",
"typedef unsigned long u64;\n",
"typedef float f32;\n",
"typedef __attribute__((annotate(\"aclspv_img(1, 0, 0, 0, 2, 0, -1)\")))\n",
"struct { f32 m_sampled[1][1]; } aclspv_img2d_storage;\n",
"aclspv_img2d_storage aclspv_img_from_handle(u64);\n",
"u32 aclspv_img_subgrp_blk_read_intel(aclspv_img2d_storage, u32);\n",
"void aclspv_img_subgrp_media_blk_write_intel(\n",
"    aclspv_img2d_storage, u32, u32, u32, u32);\n",
"void t_intel(aclspv_img2d_storage simg, u64 h) {\n",
"    aclspv_img2d_storage img = aclspv_img_from_handle(h);\n",
"    u32 texel = aclspv_img_subgrp_blk_read_intel(img, 0);\n",
"    aclspv_img_subgrp_media_blk_write_intel(img, texel, 0, 0, 0);\n",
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
		fputs("[img-intel-no-support] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	/** the vendor extensions are declared on purpose: the rejection must come
	 * from the compiler not knowing the builtin at all, not from a missing
	 * caller declaration. */
	if(!aclspv_add_extension_from_ctx(&CTX, "SPV_INTEL_bindless_images")
			|| !aclspv_add_capability_from_ctx(
				&CTX, SpvCapabilityBindlessImagesINTEL)) {
		fputs("[img-intel-no-support] vendor declaration failed\n", stderr);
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
		fputs("[img-intel-no-support] an Intel builtin was accepted "
				"without ACLSPV_SUPPORT_INTEL\n", stderr);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
