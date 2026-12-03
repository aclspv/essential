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

/** a cooperative load's stride must be a literal that describes a step.
 *
 * the stride is evaluated at the call site, so a runtime value has no place to
 * go — `OpCooperativeMatrixLoadKHR` takes an ID of a constant — and a stride
 * smaller than one component cannot separate two of them. both are refused
 * rather than derived into something the caller did not ask for.
 * */
static const char* const s_head[] = {
"typedef float f32;\n",
"typedef f32 f32x4 __attribute__((ext_vector_type(4)));\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #0)\")))\n",
"    __attribute__((annotate(\"aclspv_rowmgr\")))\n",
"    struct { f32x4 c[4]; } coop_row;\n",
"coop_row aclspv_coopload(const f32* p, unsigned stride) __attribute__((overloadable));\n",
"void aclspv_coopstore(f32* p, coop_row m) __attribute__((overloadable));\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
};

static const char* const s_var_stride[] = {
"void t(\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) f32* in,\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) f32* out\n",
") {\n",
"    unsigned s = 2u;\n",
"    coop_row m = aclspv_coopload(in, s);\n",
"    aclspv_coopstore(out, m);\n",
"}\n",
};

static const char* const s_small_stride[] = {
"void t(\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) f32* in,\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) f32* out\n",
") {\n",
"    coop_row m = aclspv_coopload(in, 2u);\n",
"    aclspv_coopstore(out, m);\n",
"}\n",
};

/** compile `s_head + c_kernel` and report the result. */
static aclspv_compile_t s_build(
		const char* const*	c_kernel
		, unsigned		c_n
		) {
	struct CXUnsavedFile	files[2];
	const char*		ARG[] = {"main.c"};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	aclspv_compile_t	RET;
	char			src[2048];
	unsigned		i;

	src[0] = 0;

	acltestcfg();
	acltest_concat(src, s_head, (unsigned)(sizeof(s_head) / sizeof(s_head[0])));

	for(i = 0; i < c_n; ++i)
		strcat(src, c_kernel[i]);

	files[0].Contents	= src;
	files[0].Filename	= "main.c";
	files[0].Length		= (unsigned long)strlen(src);

	files[1].Contents	= s_oclbase;
	files[1].Filename	= "opencl-c-base.h";
	files[1].Length		= sizeof(s_oclbase) - 1;

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0		= ACLSPV_CTX_FLAG0_SYMBOL;
	usrcfg.m_mdl_mem	= SpvMemoryModelVulkan;
	usrcfg.m_ver_spv	= aclspv_ver_spv(1, 6);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[matrix-coop-stride-fail] init failed\n", stderr);
		return ACLSPV_COMPILE_PRM_INVAL_NIL;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, files, 2, ARG, 1, 0);

	if(!CTX.m_err)
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);
	free(spirv);

	return RET ? RET : ACLSPV_COMPILE_PRM_INVAL_NIL;
}

int main(void) {
	aclspv_compile_t RET;

	RET = s_build(
			s_var_stride
			, (unsigned)(sizeof(s_var_stride) / sizeof(s_var_stride[0])));

	printf("aclspv_compile variable stride: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-stride-fail] a runtime stride was accepted\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(
			s_small_stride
			, (unsigned)(sizeof(s_small_stride) / sizeof(s_small_stride[0])));

	printf("aclspv_compile small stride: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-stride-fail] a stride below one component was accepted\n", stderr);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
