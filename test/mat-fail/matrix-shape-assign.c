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

/** a matrix is a struct of its columns, so assigning one shape into another is
 * a c type error — and it has to be REPORTED.
 *
 * the compiler inspects the frontend's diagnostics but, by default, only prints
 * them: `ACLSPV_CTX_FLAG0_KILL_ON_DIAGNOSTICS` is what turns one into a
 * failure. without it a `4x4` value would be assigned into a `4x3` variable and
 * the module would carry something nobody asked for, so this test pins the flag
 * on and checks both directions: the mismatch fails, the match compiles.
 * */
static const char* const s_head[] = {
"typedef float f4 __attribute__((ext_vector_type(4)));\n",
"typedef __attribute__((annotate(\"aclspv_colmgr\")))\n",
"    struct { f4 c[3]; } m4x3;\n",
"typedef __attribute__((annotate(\"aclspv_colmgr\")))\n",
"    struct { f4 c[4]; } m4x4;\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
};

static const char* const s_mismatch[] = {
"void t(\n",
"    __attribute__((annotate(\"aclspv_storage_class(3)\"))) f4* out\n",
") {\n",
"    m4x4 a;\n",
"    m4x3 b;\n",
"    a.c[0] = out[0].xxxx;\n",
"    b = a;\n",
"    *out = b.c[0] + a.c[0];\n",
"}\n",
};

static const char* const s_match[] = {
"void t(\n",
"    __attribute__((annotate(\"aclspv_storage_class(3)\"))) f4* out\n",
") {\n",
"    m4x4 a;\n",
"    m4x4 b;\n",
"    a.c[0] = out[0].xxxx;\n",
"    b = a;\n",
"    *out = b.c[0];\n",
"}\n",
};

/** compile `s_head + c_kernel` with the frontend's errors fatal. */
static aclspv_compile_t s_build(const char* const* c_kernel, unsigned c_n) {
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
	usrcfg.m_flag0 = ACLSPV_CTX_FLAG0_SYMBOL
		| ACLSPV_CTX_FLAG0_KILL_ON_DIAGNOSTICS;

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[matrix-shape-assign] init failed\n", stderr);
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

	RET = s_build(
			s_mismatch
			, (unsigned)(sizeof(s_mismatch) / sizeof(s_mismatch[0])));

	printf("aclspv_compile mismatched shapes: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-shape-assign] a 4x4 was assigned into a 4x3\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(
			s_match
			, (unsigned)(sizeof(s_match) / sizeof(s_match[0])));

	printf("aclspv_compile matched shapes: %d\n", (int)RET);

	if(RET) {
		fprintf(stderr, "[matrix-shape-assign] a same-shape assignment failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
