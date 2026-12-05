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
#include <aclspv/diag.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <acltest/onefile.h>

/** Vulkan 1.0 needs VK_KHR_maintenance5 (or extended_flags); if the host
 * cannot add it, the untyped descriptor-heap entry is a hard rejection. */
static const char* const s_lines[] = {
"typedef unsigned int u32;\n",
"typedef float f32;\n",
"typedef int i32;\n",
"typedef i32 __attribute__((ext_vector_type(2))) i32x2;\n",
"struct s_uimg { f32 m_sampled[1][1]; }\n",
"    __attribute__((annotate(\"aclspv_img(1, 0, 0, 0, 2, 0, -1)\")))\n",
"    __attribute__((annotate(\"aclspv_untyped_ptr(0)\")));\n",
"f32* aclspv_img_untyped_texel_pointer_ext(struct s_uimg, i32x2, u32);\n",
"__attribute__((annotate(\"aclspv_execmode0(7)\")))\n",
"__attribute__((annotate(\"aclspv_execmodel(4)\")))\n",
"void main_texel(\n",
"    __attribute__((annotate(\"aclspv_storage_class(0)\"))) struct s_uimg img\n",
") {\n",
"    i32x2 t = { 0, 0 };\n",
"    aclspv_img_untyped_texel_pointer_ext(img, t, 0);\n",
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
	return 1;
}

int main(void) {
	struct CXUnsavedFile	files[2];
	const char*		ARG[] = {"main.c"};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	aclspv_compile_t	RET;
	x_aclspv_diag*		d;
	const aclspv_diagelm_t*	e;
	aclspv_diagelm_idx_t	k;
	aclspv_wrd_t		ncfg;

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
		fputs("[img-untyped-no-vk] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	d = aclspv_diag_make(&CTX);

	if(!d || aclspv_ctx_change_diag(d, &CTX)) {
		fputs("[img-untyped-no-vk] diag setup failed\n", stderr);
		aclspv_fini_ctx(&CTX);
		return EXIT_FAILURE;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, files, 2, ARG, 1, 0);

	ncfg = 0;
	for(k = 0; k < aclspv_diag_getnum_elm(d); ++k) {
		e = aclspv_diag_getelm(d, k);
		if(e && e->m_class == ACLSPV_DIAG_CLASS_CONFIG
				&& e->m_code == ACLSPV_DIAG_CODE_NO_VK_EXT)
			++ncfg;
	}

	(void)aclspv_ctx_change_diag(0, &CTX);
	aclspv_diag_free(d);

	if(ncfg != (aclspv_wrd_t)1) {
		fputs("[img-untyped-no-vk] no NO_VK_EXT config record\n", stderr);
		aclspv_fini_ctx(&CTX);
		return EXIT_FAILURE;
	}

	if(!CTX.m_err)
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);
	free(spirv);

	printf("aclspv_compile: %d\n", (int)RET);

	if(!aclspv_compile_is_abort(RET)) {
		fputs("[img-untyped-no-vk] a failed Vulkan tryadd did not end as an abort\n", stderr);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
