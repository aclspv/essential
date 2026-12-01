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
#include <acltest/spirv.h>

/**
 * the 16-bit integer atomics, with the Intel vendor extension DECLARED BY THE
 * CALLER.
 *
 * the compiler never adds `SPV_INTEL_16bit_atomics`, `Int16AtomicsINTEL` or
 * `AtomicInt16CompareExchangeINTEL` by itself: the caller owns the vendor
 * extension, so this case adds them to the context first and the carve only
 * CHECKS them.
 * */
static const char* const s_lines[] = {
"typedef unsigned int u32;\n",
"typedef unsigned short u16;\n",
"typedef short i16;\n",
"u16 aclspv_atom_load(u16* p, u32 s, u32 m) __attribute__((overloadable));\n",
"void aclspv_atom_store(u16* p, u32 s, u32 m, u16 v) __attribute__((overloadable));\n",
"u16 aclspv_atom_exchange(u16* p, u32 s, u32 m, u16 v) __attribute__((overloadable));\n",
"u16 aclspv_atom_compare_exchange(u16* p, u32 s, u32 me, u32 mu, u16 v, u16 c)\n",
"    __attribute__((overloadable));\n",
"u16 aclspv_atom_add(u16* p, u32 s, u32 m, u16 v) __attribute__((overloadable));\n",
"u16 aclspv_atom_min(u16* p, u32 s, u32 m, u16 v) __attribute__((overloadable));\n",
"i16 aclspv_atom_max(i16* p, u32 s, u32 m, i16 v) __attribute__((overloadable));\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1, 1, 1)\")))\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"void t(\n",
"    __attribute__((annotate(\"aclspv_storage_class(4)\"))) u16* w,\n",
"    __attribute__((annotate(\"aclspv_storage_class(4)\"))) i16* wi\n",
") {\n",
"    u16 v = aclspv_atom_load(w, 2, 0x102);\n",
"    aclspv_atom_store(w, 2, 0x104, v);\n",
"    u16 x = aclspv_atom_exchange(w, 2, 0x108, v);\n",
"    u16 c = aclspv_atom_compare_exchange(w, 2, 0x108, 0x102, v, x);\n",
"    u16 a = aclspv_atom_add(w, 2, 0x108, v);\n",
"    u16 mn = aclspv_atom_min(w, 2, 0x108, v);\n",
"    i16 mx = aclspv_atom_max(wi, 2, 0x108, (i16)v);\n",
"    *w = c + a + mn + (u16)mx;\n",
"}\n",
};
static char s_src[4096];

static unsigned s_count_op(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		unsigned		c_op
		) {
	aclspv_wrdcount_t i = 5;
	unsigned n = 0;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return 0;

		if((unsigned)(rd[i] & 0xffff) == c_op)
			++n;

		i += wc;
	}

	return n;
}

static int s_has_capability(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		unsigned		c_cap
		) {
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return 0;

		if((unsigned)(rd[i] & 0xffff) == (unsigned)SpvOpCapability
				&& wc == 2 && rd[i + 1] == (aclspv_wrd_t)c_cap)
			return 1;

		i += wc;
	}

	return 0;
}

static int s_has_extension(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		const char*		c_ext
		) {
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);
		const unsigned op = (unsigned)(rd[i] & 0xffff);

		if(!wc || i + wc > c)
			return 0;

		if(op == (unsigned)SpvOpExtension) {
			const char* const STR = (const char*)&rd[i + 1];
			const aclspv_wrdcount_t MAX = (wc - 1u) * 4u;
			aclspv_wrdcount_t j = 0;

			while(j < MAX && c_ext[j] && STR[j] == c_ext[j])
				++j;

			if(j < MAX && !c_ext[j] && !STR[j])
				return 1;
		}

		i += wc;
	}

	return 0;
}

int main(void);

int main(void) {
	struct CXUnsavedFile	files[2];
	const char*		ARG[] = {"main.c"};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	aclspv_compile_t	RET;
	acltest_spirv_stats	stats;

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
		fputs("[atom-i16] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	/** the vendor extension and its capabilities are the CALLER's. */
	if(!aclspv_add_extension_from_ctx(&CTX, "SPV_INTEL_16bit_atomics")
			|| !aclspv_add_capability_from_ctx(&CTX, SpvCapabilityInt16AtomicsINTEL)
			|| !aclspv_add_capability_from_ctx(&CTX, SpvCapabilityAtomicInt16CompareExchangeINTEL)) {
		fputs("[atom-i16] cannot declare the Intel requirements\n", stderr);
		aclspv_fini_ctx(&CTX);
		return EXIT_FAILURE;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, files, 2, ARG, 1, 0);

	if(!CTX.m_err)
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);

	printf("aclspv_compile: %d\n", (int)RET);
	printf("output spirv: %p, %u\n", (void*)spirv, count);

	if(RET != ACLSPV_COMPILE_OK || !spirv) {
		fprintf(stderr, "[atom-i16] compile failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[atom-i16] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_has_capability(spirv, count, (unsigned)SpvCapabilityInt16)
			|| !s_has_capability(spirv, count, (unsigned)SpvCapabilityInt16AtomicsINTEL)
			|| !s_has_capability(spirv, count, (unsigned)SpvCapabilityAtomicInt16CompareExchangeINTEL)) {
		fputs("[atom-i16] a 16-bit capability is missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_has_extension(spirv, count, "SPV_INTEL_16bit_atomics")) {
		fputs("[atom-i16] SPV_INTEL_16bit_atomics is missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(s_count_op(spirv, count, (unsigned)SpvOpAtomicLoad) != 1
			|| s_count_op(spirv, count, (unsigned)SpvOpAtomicStore) != 1
			|| s_count_op(spirv, count, (unsigned)SpvOpAtomicExchange) != 1
			|| s_count_op(spirv, count, (unsigned)SpvOpAtomicCompareExchange) != 1
			|| s_count_op(spirv, count, (unsigned)SpvOpAtomicIAdd) != 1
			|| s_count_op(spirv, count, (unsigned)SpvOpAtomicUMin) != 1
			|| s_count_op(spirv, count, (unsigned)SpvOpAtomicSMax) != 1) {
		fputs("[atom-i16] a 16-bit atomic instruction is missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[atom-i16] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
