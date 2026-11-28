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

/** a matrix pointer re-layout is a written cast, and only where the major order
 * is not a decoration.
 *
 * - an IMPLICIT conversion between two declarations that disagree about the
 *   major order is rejected: it would silently reinterpret which declaration's
 *   order applies.
 * - an EXPLICIT cast is accepted only for a cooperative pair, whose order is a
 *   load/store operand. an ordinary matrix stores the order as a decoration of
 *   the declaration, so casting between two orders reinterprets memory and is
 *   rejected too.
 * */
static const char* const s_implicit[] = {
"typedef float f4 __attribute__((ext_vector_type(4)));\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #0)\")))\n",
"    __attribute__((annotate(\"aclspv_colmgr\")))\n",
"    struct { f4 m_col[4]; } coop_col;\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #0)\")))\n",
"    __attribute__((annotate(\"aclspv_rowmgr\")))\n",
"    struct { f4 m_row[4]; } coop_row;\n",
"f4 peek(coop_col* p);\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
"void t(void) {\n",
"    coop_row r;\n",
"    peek(&r);\n",
"}\n",
};
static const char* const s_noncoop[] = {
"typedef float f4 __attribute__((ext_vector_type(4)));\n",
"typedef __attribute__((annotate(\"aclspv_colmgr\")))\n",
"    struct { f4 m_col[4]; } f32x4x4;\n",
"typedef __attribute__((annotate(\"aclspv_rowmgr\")))\n",
"    struct { f4 m_row[4]; } f32x4x4_row;\n",
"f4 peek(f32x4x4* p);\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
"void t(void) {\n",
"    f32x4x4_row r;\n",
"    peek((f32x4x4*)&r);\n",
"}\n",
};
static char s_src[2048];

static aclspv_compile_t s_compile(const char* const* rd_lines, unsigned c_num_line) {
	struct CXUnsavedFile	files[2];
	const char*		ARG[] = {"main.c"};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	unsigned		i;

	s_src[0] = 0;

	for(i = 0; i < c_num_line; ++i)
		strcat(s_src, rd_lines[i]);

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

	if(aclspv_init_ctx(&CTX, &usrcfg))
		return CTX.m_err;

	CTX.m_err = aclspv_ctx_build3(&CTX, files, 2, ARG, 1, 0);

	if(!CTX.m_err) {
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);
	}

	free(spirv);
	aclspv_fini_ctx(&CTX);

	return CTX.m_err;
}

int main(void) {
	aclspv_compile_t RET;

	acltestcfg();

	RET = s_compile(s_implicit, (unsigned)(sizeof(s_implicit) / sizeof(s_implicit[0])));
	printf("implicit re-layout compile: %d\n", (int)RET);

	if(RET == ACLSPV_COMPILE_OK) {
		fputs("[matrix-cast-fail] an implicit matrix pointer re-layout was accepted\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_compile(s_noncoop, (unsigned)(sizeof(s_noncoop) / sizeof(s_noncoop[0])));
	printf("non-cooperative cast compile: %d\n", (int)RET);

	if(RET == ACLSPV_COMPILE_OK) {
		fputs("[matrix-cast-fail] a cast across ordinary matrix layouts was accepted\n", stderr);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
