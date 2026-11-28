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

/** a reserved prefix may not carry a body.
 *
 * both `aclspv_` and `__builtin_` name functions the compiler lowers instead of
 * calling, so a definition under either prefix competes with that lowering and
 * is reported as `ACLSPV_COMPILE_BUILTIN_BODY`.
 * */
static const char* const s_aclspv[] = {
"typedef float f32;\n",
"f32 aclspv_matdiag(f32 v) { return v; }\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
"void t(__attribute__((annotate(\"aclspv_storage_class(3)\"))) f32* out) {\n",
"    *out = aclspv_matdiag(1.0f);\n",
"}\n",
};
static const char* const s_builtin[] = {
"typedef float f32;\n",
"f32 __builtin_elementwise_foo(f32 v) { return v; }\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
"void t(__attribute__((annotate(\"aclspv_storage_class(3)\"))) f32* out) {\n",
"    *out = __builtin_elementwise_foo(1.0f);\n",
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
	usrcfg.m_flag0 = ACLSPV_CTX_FLAG0_SYMBOL;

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

	RET = s_compile(s_aclspv, (unsigned)(sizeof(s_aclspv) / sizeof(s_aclspv[0])));
	printf("aclspv body compile: %d\n", (int)RET);

	if(RET != ACLSPV_COMPILE_BUILTIN_BODY) {
		fprintf(stderr, "[builtin-body] an aclspv_ body gave %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	RET = s_compile(s_builtin, (unsigned)(sizeof(s_builtin) / sizeof(s_builtin[0])));
	printf("__builtin_ body compile: %d\n", (int)RET);

	if(RET != ACLSPV_COMPILE_BUILTIN_BODY) {
		fprintf(stderr, "[builtin-body] a __builtin_ body gave %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
