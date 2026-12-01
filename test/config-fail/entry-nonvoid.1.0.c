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

/** an entry point must return void, in every lane.
 *
 * the body is a return VALUE; before this check the compiler built a void
 * OpTypeFunction and then lowered the returning body into it.
 * */
static const char* const s_lines[] = {
"#define AC(a) __attribute__((annotate(a)))\n",
"AC(\"aclspv_execmodel(0)\")\n",
"int k(void) { return 1; }\n",
};
static char s_src[1024];

int main(void) {
	struct CXUnsavedFile	files[1];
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

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_mdl_mem = SpvMemoryModelGLSL450;
	usrcfg.m_mdl_addr = SpvAddressingModelLogical;

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[entry-nonvoid] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, files, 1, ARG, 1, 0);

	if(!CTX.m_err)
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);
	free(spirv);

	printf("aclspv_compile: %d\n", (int)RET);

	if(!RET) {
		fputs("[entry-nonvoid] a non-void entry point was emitted\n", stderr);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
