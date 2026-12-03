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

/** the rules `SPV_EXT_cooperative_matrix_maintenance1` puts on a conversion
 * between two cooperative matrices:
 *
 *   - the SCOPE matches
 *   - the USE direction is accumulator <-> A | B
 *   - the component converts within its kind (Op[F,S,U]Convert)
 *   - without the transpose the shapes are equal, with it they mirror
 *   - a transposing conversion takes an accumulator and produces A or B
 *   - a signedness change alone is `OpBitcast`, which the extension does NOT
 *     relax: the use has to stay put and no transpose rides along
 * */
static const char* const s_head[] = {
"typedef float f32;\n",
"typedef _Float16 f16;\n",
"typedef f32 f32x4 __attribute__((ext_vector_type(4)));\n",
"typedef f16 f16x4 __attribute__((ext_vector_type(4)));\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #2)\")))\n",
"    struct { f32x4 c[4]; } acc_f32;\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#2, #2)\")))\n",
"    struct { f32x4 c[4]; } acc_wg;\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #0)\")))\n",
"    struct { f16x4 c[4]; } a_f16;\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #2)\")))\n",
"    struct { f16x4 c[4]; } acc_f16;\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #0)\")))\n",
"    struct { f32x4 c[4]; } a_f32;\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #0)\")))\n",
"    struct { f16x4 c[3]; } a_f16_3;\n",
"typedef unsigned u32;\n",
"typedef int i32;\n",
"typedef i32 i32x4 __attribute__((ext_vector_type(4)));\n",
"typedef u32 u32x4 __attribute__((ext_vector_type(4)));\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #2)\")))\n",
"    struct { i32x4 c[4]; } acc_i32;\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #0)\")))\n",
"    struct { u32x4 c[4]; } a_u32;\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
"void t(\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) f32* in,\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) f16* out\n",
") {\n",
"    acc_f32 m;\n",
"    acc_wg w;\n",
"    a_f16 a;\n",
"    a_f16_3 a3;\n",
"    acc_f16 q;\n",
"    a_f32 a32;\n",
"    acc_f32 r;\n",
"    acc_i32 mi;\n",
"    a_u32 au;\n",
"    *in = 0.0f;\n",
"    *out = (f16)0.0f;\n",
"    m = m;\n",
"    w = w;\n",
"    a = a;\n",
"    a3 = a3;\n",
"    q = q;\n",
"    a32 = a32;\n",
"    r = r;\n",
"    mi = mi;\n",
"    au = au;\n",
};

#define	S_TAIL(c_decl, c_body)						\
	c_decl								\
	"    " c_body ";\\n"						\
	"    *out = 1.0f;\\n"						\
	"}\\n"

static const char* const K_SHAPE[] = {
S_TAIL("a_f16_3 aclspv_matcvrt(acc_f32 m) __attribute__((overloadable));\n",
	"a3 = aclspv_matcvrt(m)"),
};

/** both are accumulators: the direction the extension allows is
 * accumulator <-> A | B, so two accumulators cannot convert. */
static const char* const K_USE[] = {
S_TAIL("acc_f16 aclspv_matcvrt(acc_f32 m) __attribute__((overloadable));\n",
	"q = aclspv_matcvrt(m)"),
};

static const char* const K_SCOPE[] = {
S_TAIL("a_f16 aclspv_matcvrt(acc_wg m) __attribute__((overloadable));\n",
	"a = aclspv_matcvrt(w)"),
};

/** the direction allows A | B -> accumulator, but a TRANSPOSING conversion
 * must produce A | B and take an accumulator. */
static const char* const K_TR_USE[] = {
S_TAIL("acc_f16 aclspv_matcvrt(a_f32 m)\n"
	"    __attribute__((overloadable))\n"
	"    __attribute__((annotate(\"aclspv_mat_coop_transpose\")));\n",
	"q = aclspv_matcvrt(a32)"),
};

/** `OpBitcast` renames the same bits: the USE has to stay exactly as it was,
 * so a signedness conversion cannot also move the tile from an accumulator to
 * A — that is what `Op[SU]Convert` does, and it changes the width too. */
static const char* const K_SIGN_USE[] = {
S_TAIL("a_u32 aclspv_matcvrt(acc_i32 m) __attribute__((overloadable));\n",
	"au = aclspv_matcvrt(mi)"),
};

/** a transpose rides on the instruction, and `OpBitcast` cannot be decorated
 * with one: the tile keeps its sides along with its use. */
static const char* const K_SIGN_TR[] = {
S_TAIL("a_u32 aclspv_matcvrt(acc_i32 m)\n"
	"    __attribute__((overloadable))\n"
	"    __attribute__((annotate(\"aclspv_mat_coop_transpose\")));\n",
	"au = aclspv_matcvrt(mi)"),
};

static char s_src[4096];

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
		fputs("[matrix-coop-cvrt-fail] init failed\n", stderr);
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

	RET = s_build(K_SHAPE, (unsigned)(sizeof(K_SHAPE) / sizeof(K_SHAPE[0])));
	printf("aclspv_compile shape: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-cvrt-fail] the shapes were allowed to differ\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(K_USE, (unsigned)(sizeof(K_USE) / sizeof(K_USE[0])));
	printf("aclspv_compile use: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-cvrt-fail] an accumulator converted into an accumulator\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(K_SCOPE, (unsigned)(sizeof(K_SCOPE) / sizeof(K_SCOPE[0])));
	printf("aclspv_compile scope: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-cvrt-fail] two scopes were mixed\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(K_TR_USE, (unsigned)(sizeof(K_TR_USE) / sizeof(K_TR_USE[0])));
	printf("aclspv_compile transposing use: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-cvrt-fail] a transposing conversion produced an accumulator\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(K_SIGN_USE, (unsigned)(sizeof(K_SIGN_USE) / sizeof(K_SIGN_USE[0])));
	printf("aclspv_compile signedness with a moving use: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-cvrt-fail] a signedness conversion moved the use, "
				"which OpBitcast cannot carry\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(K_SIGN_TR, (unsigned)(sizeof(K_SIGN_TR) / sizeof(K_SIGN_TR[0])));
	printf("aclspv_compile signedness with a transpose: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-cvrt-fail] a signedness conversion transposed, "
				"which OpBitcast cannot carry\n", stderr);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
