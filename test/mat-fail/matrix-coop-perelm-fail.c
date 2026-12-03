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

/** the shape `OpCooperativeMatrixPerElementOpEXT` fixes:
 *
 *   - the result type MATCHES the operand's — the op walks a matrix, it does
 *     not reshape one
 *   - the function takes (32-bit row, 32-bit column, component) and returns
 *     the component
 *   - pass-through operands are not supported yet, so a function with extra
 *     parameters is refused rather than called with nothing bound
 * */
static const char* const s_head[] = {
"typedef float f32;\n",
"typedef int i32;\n",
"typedef f32 f32x4 __attribute__((ext_vector_type(4)));\n",
"typedef i32 i32x2 __attribute__((ext_vector_type(2)));\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #2)\")))\n",
"    struct { f32x4 c[4]; } coop_acc;\n",
"typedef float f32x3 __attribute__((ext_vector_type(3)));\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #2)\")))\n",
"    struct { f32x3 c[4]; } coop_acc3;\n",
"f32 ok(i32 r, i32 c, f32 v) { return v; }\n",
"f32 bad_ret(i32 r, i32 c, f32 v) { return v; }\n",
"f32 bad_row(f32 r, i32 c, f32 v) { return v; }\n",
"f32 bad_elem(i32 r, i32 c, i32 v) { return 0.0f; }\n",
"f32 extra(i32 r, i32 c, f32 v, f32 w) { return v + w; }\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
"void t(\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) f32* in,\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) f32* out\n",
") {\n",
"    coop_acc m;\n",
"    coop_acc r;\n",
"    coop_acc3 r3;\n",
"    *in = 0.0f;\n",
"    *out = 0.0f;\n",
"    m = m;\n",
"    r = r;\n",
"    r3 = r3;\n",
};

static const char* const K_RES[] = {
"coop_acc3 aclspv_mat_coop_perelm(coop_acc m, f32 (*f)(i32, i32, f32)) __attribute__((overloadable));\n",
"    r3 = aclspv_mat_coop_perelm(m, ok);\n",
"    r3 = r3;\n",
"}\n",
};

static const char* const K_ROW[] = {
"coop_acc aclspv_mat_coop_perelm(coop_acc m, f32 (*f)(i32, i32, f32)) __attribute__((overloadable));\n",
"    r = aclspv_mat_coop_perelm(m, bad_row);\n",
"    r = r;\n",
"}\n",
};

static const char* const K_ELEM[] = {
"coop_acc aclspv_mat_coop_perelm(coop_acc m, f32 (*f)(i32, i32, f32)) __attribute__((overloadable));\n",
"    r = aclspv_mat_coop_perelm(m, bad_elem);\n",
"    r = r;\n",
"}\n",
};

/** the function takes four parameters but the call passes nothing through:
 * its parameters do not match the operands. */
static const char* const K_EXTRA[] = {
"coop_acc aclspv_mat_coop_perelm(coop_acc m, f32 (*f)(i32, i32, f32, f32)) __attribute__((overloadable));\n",
"    r = aclspv_mat_coop_perelm(m, extra);\n",
"    r = r;\n",
"}\n",
};

static char s_src[4096];

/** compile `s_head + c_kernel`; the flag decides whether the frontend or the
 * compiler is the one asked. */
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
	usrcfg.m_flag0		= ACLSPV_CTX_FLAG0_SYMBOL
		| (c_kill ? ACLSPV_CTX_FLAG0_KILL_ON_DIAGNOSTICS : (aclspv_flag32_t)0);
	usrcfg.m_mdl_mem	= SpvMemoryModelVulkan;
	usrcfg.m_ver_spv	= aclspv_ver_spv(1, 6);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[matrix-coop-perelm-fail] init failed\n", stderr);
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
		fputs("[matrix-coop-perelm-fail] the result was allowed to reshape the matrix\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(K_ROW, (unsigned)(sizeof(K_ROW) / sizeof(K_ROW[0])), 1);
	printf("aclspv_compile row parameter: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-perelm-fail] a float row was accepted\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(K_ELEM, (unsigned)(sizeof(K_ELEM) / sizeof(K_ELEM[0])), 1);
	printf("aclspv_compile element parameter: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-perelm-fail] an integer element was accepted\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(K_EXTRA, (unsigned)(sizeof(K_EXTRA) / sizeof(K_EXTRA[0])), 0);
	printf("aclspv_compile pass-through: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-perelm-fail] a function with an unbound parameter was accepted\n", stderr);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
