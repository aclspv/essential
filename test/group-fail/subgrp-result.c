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
 * See the License for the full license text, including LLVM Exceptions.
 */

#include <aclspv.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <acltest/onefile.h>

/** the RESULT TYPE of a subgroup instruction is the instruction's.
 *
 * `OpGroupNonUniformBallot` answers a four-component 32-bit vector — four
 * words of invocation mask. a declaration that says `u32` describes a
 * different instruction, so it is refused instead of emitted: a module whose
 * result type disagrees with the opcode is one a validator rejects.
 *
 * the module must be 1.3 or the version gate would answer first, so this case
 * asks for 1.3 and fails a step later.
 * */
static const char* const s_lines[] = {
"typedef unsigned int u32;\n",
"typedef _Bool b32;\n",
"u32 aclspv_subgrp_ballot(u32 e, b32 p);\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1, 1, 1)\")))\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"void t(__attribute__((annotate(\"aclspv_storage_class(4)\"))) u32* w) {\n",
"    *w = aclspv_subgrp_ballot(3, *w != 0);\n",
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
	usrcfg.m_flag0		= ACLSPV_CTX_FLAG0_SYMBOL;
	usrcfg.m_ver_spv	= aclspv_ver_spv(1, 3);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[subgrp-result-fail] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, files, 2, ARG, 1, 0);

	if(!CTX.m_err)
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);
	free(spirv);

	printf("aclspv_compile: %d\n", (int)RET);

	if(!RET) {
		fputs("[subgrp-result-fail] a ballot declared as a scalar was emitted\n"
				, stderr);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
