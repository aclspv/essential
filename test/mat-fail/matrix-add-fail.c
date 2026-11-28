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

/** a matrix sum of two different matrix types has no shape.
 *
 * `aclspv_matadd` is element-wise over ONE matrix type; a 4x4 and a 3x3 are
 * not the same type, and there is no widening that would make them one, so the
 * call is rejected instead of picking a side.
 * */
static const char* const s_lines[] = {
"typedef float f3 __attribute__((ext_vector_type(3)));\n",
"typedef float f4 __attribute__((ext_vector_type(4)));\n",
"typedef __attribute__((annotate(\"aclspv_colmgr\")))\n",
"    struct { f4 c[4]; } m4;\n",
"typedef __attribute__((annotate(\"aclspv_colmgr\")))\n",
"    struct { f3 c[3]; } m3;\n",
"__attribute__((overloadable)) m4 aclspv_matadd(m4 a, m4 b);\n",
"__attribute__((overloadable)) m4 aclspv_matadd(m4 a, m3 b);\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
"void t(\n",
"    __attribute__((annotate(\"aclspv_storage_class(1)\"))) f4* in,\n",
"    __attribute__((annotate(\"aclspv_storage_class(3)\"))) f4* out\n",
") {\n",
"    m4 x;\n",
"    m3 y;\n",
"    m4 z;\n",
"    x.c[0] = *in;\n",
"    y.c[0] = __builtin_convertvector(*in, f3);\n",
"    z = aclspv_matadd(x, y);\n",
"    *out = z.c[0];\n",
"}\n",
};
static char s_src[2048];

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

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0 = ACLSPV_CTX_FLAG0_SYMBOL;

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[matrix-add-fail] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, files, 2, ARG, 1, 0);

	if(!CTX.m_err) {
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);
	}

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);
	free(spirv);

	printf("aclspv_compile: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-add-fail] a 4x4 and a 3x3 were summed\n", stderr);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
