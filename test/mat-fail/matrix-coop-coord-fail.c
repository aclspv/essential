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

/** the shapes `OpCooperativeMatrixGetCoordinateEXT` and
 * `OpCooperativeMatrixLengthKHR` name are fixed by the specification:
 *
 *   - the coordinate's result is a vector of TWO 32-bit integers
 *   - its matrix is a cooperative matrix
 *   - its index is a 32-bit integer
 *   - the length's result is an UNSIGNED 32-bit integer
 *
 * a declaration that says otherwise would emit a module a validator rejects, so
 * it is refused here instead.
 * */

static const char* const s_head[] = {
"typedef float f32;\n",
"typedef float f32x2 __attribute__((ext_vector_type(2)));\n",
"typedef int i32;\n",
"typedef int i32x2 __attribute__((ext_vector_type(2)));\n",
"typedef f32 f32x4 __attribute__((ext_vector_type(4)));\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #2)\")))\n",
"    struct { f32x4 c[4]; } coop_acc;\n",
"typedef __attribute__((annotate(\"aclspv_colmgr\")))\n",
"    struct { f32x4 c[4]; } mat4;\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
};

/** a declaration the compiler must refuse to honour, and a body that uses it. */
#define	S_CASE(c_decl, c_body)						\
	{								\
		c_decl							\
		"void t(\n"						\
		"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) f32* in,\n"	\
		"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) i32* out\n"	\
		") {\n"							\
		"    coop_acc m;\n"					\
		"    mat4 p;\n"						\
		"    f32x2 cf;\n"					\
		"    i32x2 ci;\n"					\
		"    i32 i;\n"						\
		"    m = m;\n"						\
		"    p = p;\n"						\
		"    i = i;\n"						\
		"    cf = cf;\n"					\
		"    ci = ci;\n"					\
		"    *in = 0.0f;\n"					\
		"    *out = 0;\n"					\
		c_body							\
	}

static const char* const K_RES[] = S_CASE(
"f32x2 aclspv_mat_coop_get_coord(coop_acc m, i32 i) __attribute__((overloadable));\n",
"    cf = aclspv_mat_coop_get_coord(m, i);\n"
"    *out = cf[0];\n"
"}\n");

static const char* const K_MAT[] = S_CASE(
"i32x2 aclspv_mat_coop_get_coord(coop_acc m, i32 i) __attribute__((overloadable));\n",
"    ci = aclspv_mat_coop_get_coord(p, i);\n"
"    *out = ci[0];\n"
"}\n");

static const char* const K_IDX[] = S_CASE(
"i32x2 aclspv_mat_coop_get_coord(coop_acc m, i32 i) __attribute__((overloadable));\n",
"    ci = aclspv_mat_coop_get_coord(m, *in);\n"
"    *out = ci[0];\n"
"}\n");

static const char* const K_LEN[] = S_CASE(
"i32 aclspv_mat_coop_len(coop_acc m) __attribute__((overloadable));\n",
"    i = aclspv_mat_coop_len(m);\n"
"    *out = i;\n"
"}\n");

static char s_src[4096];

/** compile `s_head + c_kernel` (declarations come after the body) and report
 * the result. */
static aclspv_compile_t s_build(
		const char* const*	c_kernel
		, unsigned		c_n
		, const aclspv_bool_t	c_kill
		) {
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
	/** a mismatched ARGUMENT is the frontend's catch, a mismatched
	 * DECLARATION is the compiler's: the flag decides which one is asked. */
	usrcfg.m_flag0		= ACLSPV_CTX_FLAG0_SYMBOL
		| (c_kill ? ACLSPV_CTX_FLAG0_KILL_ON_DIAGNOSTICS : (aclspv_flag32_t)0);
	usrcfg.m_mdl_mem	= SpvMemoryModelVulkan;
	usrcfg.m_ver_spv	= aclspv_ver_spv(1, 6);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[matrix-coop-coord-fail] init failed\n", stderr);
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

	RET = s_build(K_RES, (unsigned)(sizeof(K_RES) / sizeof(K_RES[0])), 0);
	printf("aclspv_compile result type: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-coord-fail] a float result was accepted\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(K_MAT, (unsigned)(sizeof(K_MAT) / sizeof(K_MAT[0])), 1);
	printf("aclspv_compile matrix operand: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-coord-fail] an ordinary matrix was accepted\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(K_IDX, (unsigned)(sizeof(K_IDX) / sizeof(K_IDX[0])), 1);
	printf("aclspv_compile index type: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-coord-fail] a float index was accepted\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(K_LEN, (unsigned)(sizeof(K_LEN) / sizeof(K_LEN[0])), 0);
	printf("aclspv_compile length type: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-coord-fail] a signed length was accepted\n", stderr);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
