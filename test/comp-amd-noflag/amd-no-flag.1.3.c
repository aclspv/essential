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

/** amd-no-flag
 *
 * the AMD lane is gated twice: the build enables it, and the context has to set
 * `ACLSPV_CTX_FLAG0_VENDOR_AMD`. `SPV_AMD_shader_ballot` and `Groups` are
 * declared here, so the refusal can only come from the bit.
 * */
static const char* const s_lines[] = {
"typedef unsigned int u32;\n",
"u32 aclspv_grp_umax_nonuniform(u32 e, u32 op, u32 x);\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1, 1, 1)\")))\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"void t_grp_amd(__attribute__((annotate(\"aclspv_storage_class(4)\"))) u32* w) {\n",
"    *w = aclspv_grp_umax_nonuniform(2, 0, *w);\n",
"}\n",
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

	/** deliberately NO `ACLSPV_CTX_FLAG0_VENDOR_AMD`: the lane is built into
	 * this compiler, and this context still may not use it. */
	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0 = ACLSPV_CTX_FLAG0_SYMBOL;
	usrcfg.m_mdl_mem = SpvMemoryModelGLSL450;

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[amd-no-flag] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	if(!aclspv_add_extension_from_ctx(&CTX, "SPV_AMD_shader_ballot")
			|| !aclspv_add_capability_from_ctx(&CTX, SpvCapabilityGroups)) {
		fputs("[amd-no-flag] vendor declaration failed\n", stderr);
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
		fputs("[amd-no-flag] a AMD instruction was emitted without "
				"ACLSPV_CTX_FLAG0_VENDOR_AMD\n", stderr);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
