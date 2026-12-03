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

/** every rule `SPV_EXT_cooperative_matrix_maintenance1` puts on
 * `OpCooperativeMatrixConvertUseEXT` is checked, and a violation is refused
 * rather than emitted:
 *
 *   - the component is shared (or an integer differing only in signedness)
 *   - the SCOPE matches
 *   - the USE direction is accumulator <-> A | B
 *   - without the transpose decoration the shape is equal, with it mirrored
 *   - a transposing conversion takes an accumulator and produces A | B
 * */
static const char* const s_head[] = {
"typedef float f32;\n",
"typedef f32 f32x4 __attribute__((ext_vector_type(4)));\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #2)\")))\n",
"    struct { f32x4 c[4]; } acc_sg;\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#2, #2)\")))\n",
"    struct { f32x4 c[4]; } acc_wg;\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #0)\")))\n",
"    struct { f32x4 c[4]; } a_sg;\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #0)\")))\n",
"    struct { f32x4 c[3]; } a_sg_wide;\n",
"typedef _Float16 f16;\n",
"typedef f16 f16x4 __attribute__((ext_vector_type(4)));\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #0)\")))\n",
"    struct { f16x4 c[4]; } a_sg_f16;\n",
};

/* each kernel is compiled on its own; the placeholder above is replaced. */
static const char* const K_USE[] = {
"acc_sg aclspv_mat_coop_cvrtuse(acc_sg m) __attribute__((overloadable));\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
"void t(\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) f32* in,\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) f32* out\n",
") {\n",
"    acc_sg a;\n",
"    acc_sg b;\n",
"    b = aclspv_mat_coop_cvrtuse(a);\n",
"    a = b;\n",
"    in[0] = 0.0f;\n",
"    out[0] = 0.0f;\n",
"}\n",
};

static const char* const K_SCOPE[] = {
"a_sg aclspv_mat_coop_cvrtuse(acc_wg m) __attribute__((overloadable));\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
"void t(\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) f32* in,\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) f32* out\n",
") {\n",
"    acc_wg a;\n",
"    a_sg b;\n",
"    b = aclspv_mat_coop_cvrtuse(a);\n",
"    in[0] = 0.0f;\n",
"    out[0] = 0.0f;\n",
"    b = b;\n",
"}\n",
};

static const char* const K_TR_SHAPE[] = {
"a_sg_wide aclspv_mat_coop_cvrtuse(acc_sg m)\n",
"    __attribute__((overloadable))\n",
"    __attribute__((annotate(\"aclspv_mat_coop_transpose\")));\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
"void t(\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) f32* in,\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) f32* out\n",
") {\n",
"    acc_sg a;\n",
"    a_sg_wide b;\n",
"    b = aclspv_mat_coop_cvrtuse(a);\n",
"    in[0] = 0.0f;\n",
"    out[0] = 0.0f;\n",
"    b = b;\n",
"}\n",
};

static const char* const K_TR_USE[] = {
"acc_sg aclspv_mat_coop_cvrtuse(acc_sg m)\n",
"    __attribute__((overloadable))\n",
"    __attribute__((annotate(\"aclspv_mat_coop_transpose\")));\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
"void t(\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) f32* in,\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) f32* out\n",
") {\n",
"    acc_sg a;\n",
"    acc_sg b;\n",
"    b = aclspv_mat_coop_cvrtuse(a);\n",
"    in[0] = 0.0f;\n",
"    out[0] = 0.0f;\n",
"    b = b;\n",
"}\n",
};

/** the extension relaxes a SIGNEDNESS difference and nothing more: a component
 * of another kind — or of another bit width — is what the component conversion
 * of <<aclspv_matcvrt,`aclspv_matcvrt`>> is for. */
static const char* const K_COMPONENT[] = {
"a_sg_f16 aclspv_mat_coop_cvrtuse(acc_sg m) __attribute__((overloadable));\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
"void t(\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) f32* in,\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) f16* out\n",
") {\n",
"    acc_sg a;\n",
"    a_sg_f16 b;\n",
"    b = aclspv_mat_coop_cvrtuse(a);\n",
"    in[0] = 0.0f;\n",
"    out[0] = (f16)0.0f;\n",
"    b = b;\n",
"}\n",
};

static char s_src[3072];

/** compile `s_head + c_kernel` and report the result. */
static aclspv_compile_t s_build(const char* const* c_kernel, unsigned c_n) {
	struct CXUnsavedFile	files[2];
	const char*		ARG[] = {"main.c"};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	aclspv_compile_t	RET;
	unsigned		i;

	acltestcfg();
	acltest_concat(s_src, s_head, (unsigned)(sizeof(s_head) / sizeof(s_head[0])));

	for(i = 0; i < c_n; ++i)
		strcat(s_src, c_kernel[i]);

	files[0].Contents	= s_src;
	files[0].Filename	= "main.c";
	files[0].Length		= (unsigned long)strlen(s_src);

	files[1].Contents	= s_oclbase;
	files[1].Filename	= "opencl-c-base.h";
	files[1].Length		= sizeof(s_oclbase) - 1;

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0		= ACLSPV_CTX_FLAG0_SYMBOL;
	usrcfg.m_mdl_mem	= SpvMemoryModelVulkan;
	usrcfg.m_ver_spv	= aclspv_ver_spv(1, 6);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[matrix-coop-cvrtuse-fail] init failed\n", stderr);
		return ACLSPV_COMPILE_PRM_INVAL_NIL;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, files, 2, ARG, 1, 0);

	if(!CTX.m_err)
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);
	free(spirv);

	return RET;
}

int main(void) {
	aclspv_compile_t RET;

	RET = s_build(K_USE, (unsigned)(sizeof(K_USE) / sizeof(K_USE[0])));
	printf("aclspv_compile use direction: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-cvrtuse-fail] an accumulator converted into an accumulator\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(K_SCOPE, (unsigned)(sizeof(K_SCOPE) / sizeof(K_SCOPE[0])));
	printf("aclspv_compile scope: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-cvrtuse-fail] two scopes were mixed\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(K_TR_SHAPE, (unsigned)(sizeof(K_TR_SHAPE) / sizeof(K_TR_SHAPE[0])));
	printf("aclspv_compile transposing shape: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-cvrtuse-fail] a transposing conversion did not mirror the shape\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(K_TR_USE, (unsigned)(sizeof(K_TR_USE) / sizeof(K_TR_USE[0])));
	printf("aclspv_compile transposing use: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-cvrtuse-fail] a transposing conversion produced an accumulator\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(K_COMPONENT, (unsigned)(sizeof(K_COMPONENT) / sizeof(K_COMPONENT[0])));
	printf("aclspv_compile component: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-cvrtuse-fail] a component of another kind was "
				"converted by the use conversion\n", stderr);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
