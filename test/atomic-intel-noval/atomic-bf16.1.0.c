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
 * the bfloat16 atomics, with the Intel vendor extension DECLARED BY THE
 * CALLER.
 *
 * like the 16-bit integer case, the compiler does not add the Intel
 * extension or any `AtomicBFloat16*INTEL` capability; it only checks them.
 * the `BFloat16TypeKHR` capability and `SPV_KHR_bfloat16` extension still come
 * from the type layer, and the non-Intel float add/min/max extensions are
 * added by the lowering.
 *
 * this case is compile-only: the installed SPIRV-Tools does not yet accept
 * bfloat16 atomics, so it is not handed to spirv-val.
 * */
static const char* const s_lines[] = {
"typedef unsigned int u32;\n",
"typedef __attribute__((annotate(\"aclspv_fltalias(__bf16)\"))) __float128 bf16;\n",
"bf16 aclspv_atom_load(bf16* p, u32 s, u32 m) __attribute__((overloadable));\n",
"void aclspv_atom_store(bf16* p, u32 s, u32 m, bf16 v) __attribute__((overloadable));\n",
"bf16 aclspv_atom_exchange(bf16* p, u32 s, u32 m, bf16 v) __attribute__((overloadable));\n",
"bf16 aclspv_atom_add(bf16* p, u32 s, u32 m, bf16 v) __attribute__((overloadable));\n",
"bf16 aclspv_atom_min(bf16* p, u32 s, u32 m, bf16 v) __attribute__((overloadable));\n",
"bf16 aclspv_atom_max(bf16* p, u32 s, u32 m, bf16 v) __attribute__((overloadable));\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1, 1, 1)\")))\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"void t(__attribute__((annotate(\"aclspv_storage_class(4)\"))) bf16* w) {\n",
"    *w = aclspv_atom_load(w, 2, 0x102);\n",
"    aclspv_atom_store(w, 2, 0x104, (bf16)1.0f);\n",
"    *w = aclspv_atom_exchange(w, 2, 0x108, (bf16)1.0f);\n",
"    *w = aclspv_atom_add(w, 2, 0x108, (bf16)1.0f);\n",
"    *w = aclspv_atom_min(w, 2, 0x108, (bf16)1.0f);\n",
"    *w = aclspv_atom_max(w, 2, 0x108, (bf16)1.0f);\n",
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
		fputs("[atom-bf16] init failed\n", stderr);
		return EXIT_FAILURE;
	}


	if(!aclspv_add_extension_from_ctx(&CTX, "SPV_INTEL_16bit_atomics")
			|| !aclspv_add_capability_from_ctx(&CTX, SpvCapabilityAtomicBFloat16LoadStoreINTEL)
			|| !aclspv_add_capability_from_ctx(&CTX, SpvCapabilityAtomicBFloat16AddINTEL)
			|| !aclspv_add_capability_from_ctx(&CTX, SpvCapabilityAtomicBFloat16MinMaxINTEL)) {
		fputs("[atom-bf16] cannot declare the Intel requirements\n", stderr);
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
		fprintf(stderr, "[atom-bf16] compile failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[atom-bf16] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_has_capability(spirv, count, (unsigned)SpvCapabilityBFloat16TypeKHR)
			|| !s_has_capability(spirv, count, (unsigned)SpvCapabilityAtomicBFloat16LoadStoreINTEL)
			|| !s_has_capability(spirv, count, (unsigned)SpvCapabilityAtomicBFloat16AddINTEL)
			|| !s_has_capability(spirv, count, (unsigned)SpvCapabilityAtomicBFloat16MinMaxINTEL)) {
		fputs("[atom-bf16] a bfloat16 capability is missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_has_extension(spirv, count, "SPV_INTEL_16bit_atomics")
			|| !s_has_extension(spirv, count, "SPV_KHR_bfloat16")
			|| !s_has_extension(spirv, count, "SPV_EXT_shader_atomic_float_add")
			|| !s_has_extension(spirv, count, "SPV_EXT_shader_atomic_float_min_max")) {
		fputs("[atom-bf16] a bfloat16 extension is missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(s_count_op(spirv, count, (unsigned)SpvOpAtomicLoad) != 1
			|| s_count_op(spirv, count, (unsigned)SpvOpAtomicStore) != 1
			|| s_count_op(spirv, count, (unsigned)SpvOpAtomicExchange) != 1
			|| s_count_op(spirv, count, (unsigned)SpvOpAtomicFAddEXT) != 1
			|| s_count_op(spirv, count, (unsigned)SpvOpAtomicFMinEXT) != 1
			|| s_count_op(spirv, count, (unsigned)SpvOpAtomicFMaxEXT) != 1) {
		fputs("[atom-bf16] a bfloat16 atomic instruction is missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	free(spirv);
	return EXIT_SUCCESS;
}
