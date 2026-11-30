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

/** the Intel 16-bit atomics capability is REQUIRED, never added.
 *
 * the extension alone is not enough: `Int16AtomicsINTEL` is the caller's to
 * declare, and a missing one is a hard rejection. (When the compiler is built
 * without `ACLSPV_SUPPORT_INTEL`, the whole 16-bit path is rejected even
 * earlier, which still satisfies this case.)
 * */
static const char* const s_lines[] = {
"typedef unsigned int u32;\n",
"typedef unsigned short u16;\n",
"u16 aclspv_atom_add(u16* p, u32 s, u32 m, u16 v)\n",
"    __attribute__((overloadable));\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1, 1, 1)\")))\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"void t(__attribute__((annotate(\"aclspv_storage_class(4)\"))) u16* w) {\n",
"    *w = aclspv_atom_add(w, 2, 0x108, 1);\n",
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
	usrcfg.m_flag0 = (ACLSPV_CTX_FLAG0_SYMBOL | ACLSPV_CTX_FLAG0_VENDOR_INTEL);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[atom-i16-cap-fail] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	/** the extension is declared, the arithmetic capability is NOT. */
	if(!aclspv_add_extension_from_ctx(&CTX, "SPV_INTEL_16bit_atomics")) {
		fputs("[atom-i16-cap-fail] cannot declare the extension\n", stderr);
		aclspv_fini_ctx(&CTX);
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
		fputs("[atom-i16-cap-fail] a 16-bit atomic was emitted without Int16AtomicsINTEL\n", stderr);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
