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

/** a transpose's result must be the operand's MIRROR shape.
 *
 * a 3x4 operand transposes into a 4x3 matrix, so a declaration that names
 * anything else is a different operation written by mistake — it is refused
 * rather than emitted as an `OpTranspose` whose result type the instruction
 * does not agree with.
 *
 * a cooperative matrix is refused too: `OpTranspose` takes an `OpTypeMatrix`,
 * and a cooperative matrix is a different spir-v type.
 * */
static const char* const s_head[] = {
"typedef float f4 __attribute__((ext_vector_type(4)));\n",
"typedef float f3 __attribute__((ext_vector_type(3)));\n",
"typedef __attribute__((annotate(\"aclspv_colmgr\")))\n",
"    struct { f3 c[4]; } m3x4;\n",
"typedef __attribute__((annotate(\"aclspv_colmgr\")))\n",
"    struct { f4 c[4]; } m4x4;\n",
"__attribute__((overloadable)) m4x4 aclspv_mat_transpose(m3x4 m);\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
};

static const char* const s_wrong_shape[] = {
"void t(\n",
"    __attribute__((annotate(\"aclspv_storage_class(3)\"))) f4* out\n",
") {\n",
"    m3x4 a;\n",
"    m4x4 b;\n",
"    b = aclspv_mat_transpose(a);\n",
"    *out = b.c[0];\n",
"}\n",
};

static const char* const s_coop_head[] = {
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #0)\")))\n",
"    __attribute__((annotate(\"aclspv_colmgr\")))\n",
"    struct { f4 c[4]; } coop_row;\n",
"__attribute__((overloadable)) coop_row aclspv_mat_transpose(coop_row m);\n",
};

static const char* const s_coop[] = {
"void t(\n",
"    __attribute__((annotate(\"aclspv_storage_class(3)\"))) f4* out\n",
") {\n",
"    coop_row a;\n",
"    a = aclspv_mat_transpose(a);\n",
"    *out = a.c[0];\n",
"}\n",
};

/** compile `s_head + c_extra + c_kernel` and report the result. */
static aclspv_compile_t s_build(
		const char* const*	c_extra
		, unsigned		c_ne
		, const char* const*	c_kernel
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

	for(i = 0; i < c_ne; ++i)
		strcat(src, c_extra[i]);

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
		fputs("[matrix-transpose-fail] init failed\n", stderr);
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
			0, 0
			, s_wrong_shape
			, (unsigned)(sizeof(s_wrong_shape) / sizeof(s_wrong_shape[0])));

	printf("aclspv_compile wrong shape: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-transpose-fail] a 3x4 operand was accepted for a 4x4 result\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(
			s_coop_head, (unsigned)(sizeof(s_coop_head) / sizeof(s_coop_head[0]))
			, s_coop
			, (unsigned)(sizeof(s_coop) / sizeof(s_coop[0])));

	printf("aclspv_compile coop: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-transpose-fail] a cooperative matrix was transposed\n", stderr);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
