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
 * DECLARING an atomic builtin must not add its extension or capability.
 *
 * the prototype is only a c signature; the lowering — and any extension /
 * capability it brings — belongs to the CALL. this source declares integer,
 * f16 and bf16 atomics but never calls one, so the module must carry neither
 * an atomic capability nor an atomic extension.
 *
 * the type layer may still declare what the DECLARED types need (`Float16`,
 * `BFloat16TypeKHR`, `SPV_KHR_bfloat16`); that is the type's own use, not the
 * atomic lowering's.
 * */
static const char* const s_lines[] = {
"typedef unsigned int u32;\n",
"typedef _Float16 f16;\n",
"typedef __attribute__((annotate(\"aclspv_fltalias(__bf16)\"))) __float128 bf16;\n",
"u32 aclspv_atom_add(u32* p, u32 s, u32 m, u32 v) __attribute__((overloadable));\n",
"f16 aclspv_atom_add(f16* p, u32 s, u32 m, f16 v) __attribute__((overloadable));\n",
"bf16 aclspv_atom_add(bf16* p, u32 s, u32 m, bf16 v) __attribute__((overloadable));\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1, 1, 1)\")))\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"void t(__attribute__((annotate(\"aclspv_storage_class(4)\"))) u32* w) {\n",
"    *w = *w + 1;\n",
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
	usrcfg.m_flag0 = ACLSPV_CTX_FLAG0_SYMBOL;

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[atom-decl] init failed\n", stderr);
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
		fprintf(stderr, "[atom-decl] compile failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[atom-decl] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(s_count_op(spirv, count, (unsigned)SpvOpAtomicLoad) != 0
			|| s_count_op(spirv, count, (unsigned)SpvOpAtomicStore) != 0
			|| s_count_op(spirv, count, (unsigned)SpvOpAtomicExchange) != 0
			|| s_count_op(spirv, count, (unsigned)SpvOpAtomicCompareExchange) != 0
			|| s_count_op(spirv, count, (unsigned)SpvOpAtomicIAdd) != 0
			|| s_count_op(spirv, count, (unsigned)SpvOpAtomicFAddEXT) != 0) {
		fputs("[atom-decl] a declaration emitted an atomic instruction\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(s_has_capability(spirv, count, (unsigned)SpvCapabilityInt64Atomics)
			|| s_has_capability(spirv, count, (unsigned)SpvCapabilityInt16AtomicsINTEL)
			|| s_has_capability(spirv, count, (unsigned)SpvCapabilityAtomicInt16CompareExchangeINTEL)
			|| s_has_capability(spirv, count, (unsigned)SpvCapabilityAtomicFloat16AddEXT)
			|| s_has_capability(spirv, count, (unsigned)SpvCapabilityAtomicFloat32AddEXT)
			|| s_has_capability(spirv, count, (unsigned)SpvCapabilityAtomicFloat64AddEXT)
			|| s_has_capability(spirv, count, (unsigned)SpvCapabilityAtomicFloat16MinMaxEXT)
			|| s_has_capability(spirv, count, (unsigned)SpvCapabilityAtomicFloat32MinMaxEXT)
			|| s_has_capability(spirv, count, (unsigned)SpvCapabilityAtomicFloat64MinMaxEXT)
			|| s_has_capability(spirv, count, (unsigned)SpvCapabilityAtomicBFloat16LoadStoreINTEL)
			|| s_has_capability(spirv, count, (unsigned)SpvCapabilityAtomicBFloat16AddINTEL)
			|| s_has_capability(spirv, count, (unsigned)SpvCapabilityAtomicBFloat16MinMaxINTEL)) {
		fputs("[atom-decl] a declaration added an atomic capability\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(s_has_extension(spirv, count, "SPV_EXT_shader_atomic_float_add")
			|| s_has_extension(spirv, count, "SPV_EXT_shader_atomic_float16_add")
			|| s_has_extension(spirv, count, "SPV_EXT_shader_atomic_float_min_max")
			|| s_has_extension(spirv, count, "SPV_INTEL_16bit_atomics")) {
		fputs("[atom-decl] a declaration added an atomic extension\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[atom-decl] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
