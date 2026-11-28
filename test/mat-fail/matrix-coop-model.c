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

/** a cooperative matrix needs a module the caller configured for it.
 *
 * `OpTypeCooperativeMatrixKHR` is only usable with the Vulkan memory model,
 * and that model is declared from SPIR-V 1.6 on. the memory model and the
 * version are module-wide settings the CALLER owns, so the type layer must not
 * change them: it reports the mismatch instead.
 *
 * this is the negative counterpart of test/mat: it asserts the rejection, so it
 * writes no module.
 * */
static const char* const s_lines[] = {
"typedef float f4 __attribute__((ext_vector_type(4)));\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #0)\")))\n",
"    struct { f4 m_col[4]; } f32_coop4x4;\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
"void t(void) {\n",
"    f32_coop4x4 m;\n",
"}\n",
};
static char s_src[2048];

static aclspv_compile_t s_compile(
		aclspv_wrd_t			c_mdl_mem,
		aclspv_wrd_t			c_ver_spv
		) {
	struct CXUnsavedFile	files[2];
	const char*		ARG[] = {"main.c"};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;

	files[0].Contents	= s_src;
	files[0].Filename	= "main.c";
	files[0].Length		= (unsigned long)strlen(s_src);

	files[1].Contents	= s_oclbase;
	files[1].Filename	= "opencl-c-base.h";
	files[1].Length		= sizeof(s_oclbase) - 1;

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0	= ACLSPV_CTX_FLAG0_SYMBOL;
	usrcfg.m_mdl_mem	= c_mdl_mem;
	usrcfg.m_ver_spv	= c_ver_spv;

	if(aclspv_init_ctx(&CTX, &usrcfg))
		return CTX.m_err;

	CTX.m_err = aclspv_ctx_build3(&CTX, files, 2, ARG, 1, 0);

	if(!CTX.m_err) {
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);
	}

	free(spirv);
	aclspv_fini_ctx(&CTX);

	return CTX.m_err;
}

int main(void);

int main(void) {
	aclspv_compile_t RET_OK;
	aclspv_compile_t RET_BAD;

	acltestcfg();
	acltest_concat(s_src, s_lines, (unsigned)(sizeof(s_lines) / sizeof(s_lines[0])));

	/** the configured module accepts it. */
	RET_OK = s_compile(SpvMemoryModelVulkan, aclspv_ver_spv(1, 6));

	printf("cooperative compile: %d\n", (int)RET_OK);

	if(RET_OK != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[matrix-coop-model] the configured module was rejected: %d\n"
				, (int)RET_OK);
		return EXIT_FAILURE;
	}

	/** the GLSL450 model has no Memory Operand: reject. */
	RET_BAD = s_compile(SpvMemoryModelGLSL450, aclspv_ver_spv(1, 6));

	printf("glsl450 compile: %d\n", (int)RET_BAD);

	if(RET_BAD == ACLSPV_COMPILE_OK) {
		fputs("[matrix-coop-model] a cooperative matrix was accepted without the Vulkan memory model\n", stderr);
		return EXIT_FAILURE;
	}

	/** and the model is only declared from 1.6 on. */
	RET_BAD = s_compile(SpvMemoryModelVulkan, aclspv_ver_spv(1, 5));

	printf("spir-v 1.5 compile: %d\n", (int)RET_BAD);

	if(RET_BAD == ACLSPV_COMPILE_OK) {
		fputs("[matrix-coop-model] a cooperative matrix was accepted below spir-v 1.6\n", stderr);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
