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

/** the rules `OpCooperativeMatrixReduceEXT` puts on its participants:
 *
 *   - the mask is a row, a column, or a 2x2, or `row | column`; 2x2 stands alone
 *   - the shape follows the mask: 2x2 halves both sides, a row reduction keeps
 *     the rows, a column one keeps the columns
 *   - both types are accumulators
 *   - the combiner takes exactly two components and returns one
 * */
static const char* const s_head[] = {
"typedef float f32;\n",
"typedef f32 f32x4 __attribute__((ext_vector_type(4)));\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #2)\")))\n",
"    struct { f32x4 c[4]; } acc4;\n",
"typedef float f32x3 __attribute__((ext_vector_type(3)));\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #2)\")))\n",
"    struct { f32x4 c[3]; } acc3;\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #2)\")))\n",
"    struct { f32x3 c[4]; } acc_r3;\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #0)\")))\n",
"    struct { f32x4 c[4]; } a4;\n",
"f32 add2(f32 a, f32 b) { return a + b; }\n",
"f32 add3(f32 a, f32 b, f32 c) { return a + b + c; }\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
"void t(\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) f32* in,\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) f32* out\n",
") {\n",
"    acc4 m;\n",
"    acc3 n;\n",
"    acc4 r;\n",
"    acc_r3 r3;\n",
"    a4 p;\n",
"    *in = 0.0f;\n",
"    *out = 0.0f;\n",
"    m = m;\n",
"    n = n;\n",
"    p = p;\n",
"    r = r;\n",
"    r3 = r3;\n",
};

#define	S_BODY(c_decl, c_body)					\
	c_decl							\
	"    r = " c_body ";\\n"					\
	"    *out = 1.0f;\\n"					\
	"    r = r;\\n"						\
	"}\\n"

static const char* const K_MODE[] = {
S_BODY("acc4 aclspv_mat_coop_reduce(acc4 m, int mode, f32 (*c)(f32, f32)) __attribute__((overloadable));\n",
	"aclspv_mat_coop_reduce(m, 5, add2)"),
};

/** a row reduction keeps the ROWS: a 3-row result over a 4-row matrix has no
 * meaning. the declared return type is what the carve checks. */
static const char* const K_SHAPE[] = {
"acc_r3 aclspv_mat_coop_reduce(acc4 m, int mode, f32 (*c)(f32, f32)) __attribute__((overloadable));\n",
"    r3 = aclspv_mat_coop_reduce(m, 1, add2);\n",
"    *out = 1.0f;\n",
"    r3 = r3;\n",
"}\n",
};

static const char* const K_COMBINE[] = {
S_BODY("acc4 aclspv_mat_coop_reduce(acc4 m, int mode, f32 (*c)(f32, f32)) __attribute__((overloadable));\n",
	"aclspv_mat_coop_reduce(m, 1, add3)"),
};

static const char* const K_USE[] = {
S_BODY("acc4 aclspv_mat_coop_reduce(a4 m, int mode, f32 (*c)(f32, f32)) __attribute__((overloadable));\n",
	"aclspv_mat_coop_reduce(p, 4, add2)"),
};

static char s_src[4096];

/** compile `s_head + c_kernel`; the declaration sits before the body so the
 * frontend has nothing to complain about. */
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
	/** the frontend catches a mismatched ARGUMENT (a combiner of the wrong
	 * shape, a non-accumulator where one is declared); the compiler catches a
	 * mismatched DECLARATION (the mask, the resulting shape). both are asked. */
	usrcfg.m_flag0		= ACLSPV_CTX_FLAG0_SYMBOL
		| (c_kill ? ACLSPV_CTX_FLAG0_KILL_ON_DIAGNOSTICS : (aclspv_flag32_t)0);
	usrcfg.m_mdl_mem	= SpvMemoryModelVulkan;
	usrcfg.m_ver_spv	= aclspv_ver_spv(1, 6);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[matrix-coop-reduce-fail] init failed\n", stderr);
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

	RET = s_build(K_MODE, (unsigned)(sizeof(K_MODE) / sizeof(K_MODE[0])), 0);
	printf("aclspv_compile mode: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-reduce-fail] 2x2 was combined with another mode\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(K_SHAPE, (unsigned)(sizeof(K_SHAPE) / sizeof(K_SHAPE[0])), 0);
	printf("aclspv_compile shape: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-reduce-fail] a row reduction changed the row count\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(K_COMBINE, (unsigned)(sizeof(K_COMBINE) / sizeof(K_COMBINE[0])), 1);
	printf("aclspv_compile combiner: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-reduce-fail] a three-parameter combiner was accepted\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(K_USE, (unsigned)(sizeof(K_USE) / sizeof(K_USE[0])), 1);
	printf("aclspv_compile use: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-reduce-fail] a non-accumulator was reduced\n", stderr);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
