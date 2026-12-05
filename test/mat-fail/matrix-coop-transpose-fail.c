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

/** a cooperative transpose is a USE CONVERSION, so the extension's rules bind:
 *
 *   - the operand must be an accumulator and the result A | B; a transpose that
 *     keeps the use — or lands on an accumulator — has no instruction at all
 *   - the sides swap, so the shapes are mirrored
 *   - the use change is IMPLICIT in `aclspv_mat_transpose`, and
 *     `ACLSPV_CTX_FLAG0_MAT_COOP_NO_TRANSPOSE_IMPLICIT` forbids taking it: the
 *     caller then writes `aclspv_mat_coop_cvrtuse` with the annotation, which
 *     says so out loud.
 * */
static const char* const s_head[] = {
"typedef float f4 __attribute__((ext_vector_type(4)));\n",
"typedef float f3 __attribute__((ext_vector_type(3)));\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #2)\")))\n",
"    struct { f4 c[4]; } acc4;\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #2)\")))\n",
"    struct { f4 c[3]; } acc43;\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #0)\")))\n",
"    struct { f4 c[4]; } a4;\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #0)\")))\n",
"    struct { f3 c[4]; } a34;\n",
};

#define	S_CASE(c_decl, c_body)						\
	c_decl								\
	"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n"		\
	"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n"	\
	"void t(\n"							\
	"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) f4* out\n"	\
	") {\n"								\
	"    acc4 m;\n"							\
	"    acc43 n;\n"							\
	"    a4 a;\n"							\
	"    a34 b;\n"							\
	"    *out = 0.0f;\n"						\
	"    m = m;\n"							\
	"    n = n;\n"							\
	"    a = a;\n"							\
	"    b = b;\n"							\
	c_body								\
	"}\n"

/** the flag forbids the implicit use change. */
static const char* const K_FLAG[] = {
S_CASE("a4 aclspv_mat_transpose(acc4 m) __attribute__((overloadable));\n",
	"    a = aclspv_mat_transpose(m);\n"),
};

/** the result must be A | B, never an accumulator. */
static const char* const K_ACC[] = {
S_CASE("acc4 aclspv_mat_transpose(acc4 m) __attribute__((overloadable));\n",
	"    m = aclspv_mat_transpose(m);\n"),
};

/** a transpose that keeps the use has no instruction. */
static const char* const K_SAME_USE[] = {
S_CASE("a4 aclspv_mat_transpose(a4 m) __attribute__((overloadable));\n",
	"    a = aclspv_mat_transpose(a);\n"),
};

/** the sides swap: a 4x3 accumulator transposes into a 3x4 A, not a 4x4 one. */
static const char* const K_SHAPE[] = {
S_CASE("a4 aclspv_mat_transpose(acc43 m) __attribute__((overloadable));\n",
	"    a = aclspv_mat_transpose(n);\n"),
};

static char s_src[4096];

static aclspv_compile_t s_build(
		const char* const*	c_kernel
		, unsigned		c_n
		, const aclspv_bool_t	c_flag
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
	usrcfg.m_flag0		= ACLSPV_CTX_FLAG0_SYMBOL
		| (c_flag
			? (aclspv_wrd_t)ACLSPV_CTX_FLAG0_MAT_COOP_NO_TRANSPOSE_IMPLICIT
			: (aclspv_wrd_t)0);
	usrcfg.m_mdl_mem	= SpvMemoryModelVulkan;
	usrcfg.m_ver_spv	= aclspv_ver_spv(1, 6);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[matrix-coop-transpose-fail] init failed\n", stderr);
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

	RET = s_build(K_FLAG, (unsigned)(sizeof(K_FLAG) / sizeof(K_FLAG[0])), 1);
	printf("aclspv_compile implicit forbidden: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-transpose-fail] the flag did not forbid the implicit change\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(K_ACC, (unsigned)(sizeof(K_ACC) / sizeof(K_ACC[0])), 0);
	printf("aclspv_compile accumulator result: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-transpose-fail] a transpose landed on an accumulator\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(K_SAME_USE, (unsigned)(sizeof(K_SAME_USE) / sizeof(K_SAME_USE[0])), 0);
	printf("aclspv_compile same use: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-transpose-fail] a use-preserving transpose was accepted\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(K_SHAPE, (unsigned)(sizeof(K_SHAPE) / sizeof(K_SHAPE[0])), 0);
	printf("aclspv_compile shape: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-transpose-fail] a non-mirroring transpose was accepted\n", stderr);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
