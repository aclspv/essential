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
#include <acltest/compile.h>
#include <acltest/spirv.h>

/**
 * the floating-point atomic builtins:
 *
 *	load / store / exchange are the core instructions (a float scalar is a
 *	legal atomic scalar for them);
 *	add / min / max become OpAtomicFAddEXT / OpAtomicFMinEXT /
 *	OpAtomicFMaxEXT, and bring in the extension + width capability on first
 *	use.
 *
 * 32- and 64-bit floats are both covered: the extension's capability is per
 * width.
 *
 * the semantics constants carry `WorkgroupMemory` (`0x100`): a Vulkan module
 * rejects a non-Relaxed order that names no storage-class semantics bit.
 * */
static const char* const S_SRC_ATOM_FLOAT[] = {
"typedef unsigned int u32;\n",
"typedef float f32;\n",
"typedef double f64;\n",
"typedef _Float16 f16;\n",
"#define ACQ (2 | 0x100)\n#define REL (4 | 0x100)\n#define AR (8 | 0x100)\n",
"f32 aclspv_atom_load(f32* p, u32 s, u32 m) __attribute__((overloadable));\n",
"f64 aclspv_atom_load(f64* p, u32 s, u32 m) __attribute__((overloadable));\n",
"void aclspv_atom_store(f32* p, u32 s, u32 m, f32 v) __attribute__((overloadable));\n",
"void aclspv_atom_store(f64* p, u32 s, u32 m, f64 v) __attribute__((overloadable));\n",
"f32 aclspv_atom_exchange(f32* p, u32 s, u32 m, f32 v) __attribute__((overloadable));\n",
"f64 aclspv_atom_exchange(f64* p, u32 s, u32 m, f64 v) __attribute__((overloadable));\n",
"f32 aclspv_atom_add(f32* p, u32 s, u32 m, f32 v) __attribute__((overloadable));\n",
"f64 aclspv_atom_add(f64* p, u32 s, u32 m, f64 v) __attribute__((overloadable));\n",
"f32 aclspv_atom_min(f32* p, u32 s, u32 m, f32 v) __attribute__((overloadable));\n",
"f64 aclspv_atom_min(f64* p, u32 s, u32 m, f64 v) __attribute__((overloadable));\n",
"f32 aclspv_atom_max(f32* p, u32 s, u32 m, f32 v) __attribute__((overloadable));\n",
"f64 aclspv_atom_max(f64* p, u32 s, u32 m, f64 v) __attribute__((overloadable));\n",
"f16 aclspv_atom_load(f16* p, u32 s, u32 m) __attribute__((overloadable));\n",
"void aclspv_atom_store(f16* p, u32 s, u32 m, f16 v) __attribute__((overloadable));\n",
"f16 aclspv_atom_exchange(f16* p, u32 s, u32 m, f16 v) __attribute__((overloadable));\n",
"f16 aclspv_atom_add(f16* p, u32 s, u32 m, f16 v) __attribute__((overloadable));\n",
"f16 aclspv_atom_min(f16* p, u32 s, u32 m, f16 v) __attribute__((overloadable));\n",
"f16 aclspv_atom_max(f16* p, u32 s, u32 m, f16 v) __attribute__((overloadable));\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1, 1, 1)\")))\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"void t_atom_float(\n",
"    __attribute__((annotate(\"aclspv_storage_class(4)\"))) f32* wf32,\n",
"    __attribute__((annotate(\"aclspv_storage_class(4)\"))) f64* wf64,\n",
"    __attribute__((annotate(\"aclspv_storage_class(4)\"))) f16* wf16\n",
") {\n",
"    f32 v32 = aclspv_atom_load(wf32, 2, ACQ);\n",
"    aclspv_atom_store(wf32, 2, REL, v32);\n",
"    f32 x32 = aclspv_atom_exchange(wf32, 2, AR, v32);\n",
"    f32 a32 = aclspv_atom_add(wf32, 2, AR, v32);\n",
"    f32 mn32 = aclspv_atom_min(wf32, 2, AR, v32);\n",
"    f32 mx32 = aclspv_atom_max(wf32, 2, AR, v32);\n",
"    f64 v64 = aclspv_atom_load(wf64, 2, ACQ);\n",
"    aclspv_atom_store(wf64, 2, REL, v64);\n",
"    f64 x64 = aclspv_atom_exchange(wf64, 2, AR, v64);\n",
"    f64 a64 = aclspv_atom_add(wf64, 2, AR, v64);\n",
"    f64 mn64 = aclspv_atom_min(wf64, 2, AR, v64);\n",
"    f64 mx64 = aclspv_atom_max(wf64, 2, AR, v64);\n",
"    f16 v16 = aclspv_atom_load(wf16, 2, ACQ);\n",
"    aclspv_atom_store(wf16, 2, REL, v16);\n",
"    f16 x16 = aclspv_atom_exchange(wf16, 2, AR, v16);\n",
"    f16 a16 = aclspv_atom_add(wf16, 2, AR, v16);\n",
"    f16 mn16 = aclspv_atom_min(wf16, 2, AR, v16);\n",
"    f16 mx16 = aclspv_atom_max(wf16, 2, AR, v16);\n",
"    *wf32 = x32 + a32 + mn32 + mx32;\n",
"    *wf64 = x64 + a64 + mn64 + mx64;\n",
"    *wf16 = x16 + a16 + mn16 + mx16;\n",
"}\n"
};

/** count the instructions with `c_op`. */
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

/** 1 when the module carries the capability. */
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

/** 1 when the module declares `c_ext` with `OpExtension`. */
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

/** the word count of the first `c_op` instruction, or 0. */
static unsigned s_first_wc(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		unsigned		c_op
		) {
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return 0;

		if((unsigned)(rd[i] & 0xffff) == c_op)
			return wc;

		i += wc;
	}

	return 0;
}

/** join the source fragments into one NUL-terminated buffer.
 *
 * the fragments stay separate string literals on purpose: one long literal
 * would trip the C90 minimum translation limit, and the source does not fit
 * in it once every atomic shape is declared. */
static char* s_join(
		const char* const*	rd_part,
		size_t			c_part
		) {
	size_t	total = 0;
	size_t	off = 0;
	size_t	i;
	char*	buf;

	for(i = 0; i < c_part; ++i)
		total += strlen(rd_part[i]);

	buf = (char*)malloc(total + 1);
	if(!buf)
		return 0;

	for(i = 0; i < c_part; ++i) {
		const size_t n = strlen(rd_part[i]);

		memcpy(&buf[off], rd_part[i], n);
		off += n;
	}

	buf[off] = '\0';
	return buf;
}

int main(void);

int main(void) {
	struct CXUnsavedFile	files[2];
	const char*		ARG[] = {"main.c"};
	char*			src;
	aclspv_compile_t	RET;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	acltest_spirv_stats	stats;
	unsigned		c_fn;
	unsigned		c_call;

	acltestcfg();

	src = s_join(S_SRC_ATOM_FLOAT, sizeof(S_SRC_ATOM_FLOAT) / sizeof(S_SRC_ATOM_FLOAT[0]));
	if(!src) {
		fputs("[atom-f] cannot join the source\n", stderr);
		return EXIT_FAILURE;
	}

	files[0].Contents	= src;
	files[0].Filename	= "main.c";
	files[0].Length		= (unsigned long)strlen(src);

	files[1].Contents	= s_oclbase;
	files[1].Filename	= "opencl-c-base.h";
	files[1].Length		= sizeof(s_oclbase) - 1;

	RET = dbg_aclspv_compile(
			files, 2, ARG, 1
			, &count, &spirv, 0, 0);

	free(src);

	printf("aclspv_compile: %d\n", (int)RET);
	printf("output spirv: %p, %u\n", (void*)spirv, count);

	if(RET != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[atom-f] compile failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	if(!spirv) {
		fputs("[atom-f] compile produced no spir-v\n", stderr);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[atom-f] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	c_fn = s_count_op(spirv, count, (unsigned)SpvOpFunction);
	c_call = s_count_op(spirv, count, (unsigned)SpvOpFunctionCall);

	if(c_fn != 1 || c_call != 0) {
		fprintf(stderr, "[atom-f] functions %u, calls %u; expected 1 and 0\n"
				, c_fn, c_call);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_has_extension(spirv, count, "SPV_EXT_shader_atomic_float_add")
			|| !s_has_extension(spirv, count, "SPV_EXT_shader_atomic_float16_add")
			|| !s_has_extension(spirv, count, "SPV_EXT_shader_atomic_float_min_max")) {
		fputs("[atom-f] a float-atomic extension is missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_has_capability(spirv, count, (unsigned)SpvCapabilityAtomicFloat16AddEXT)
			|| !s_has_capability(spirv, count, (unsigned)SpvCapabilityAtomicFloat32AddEXT)
			|| !s_has_capability(spirv, count, (unsigned)SpvCapabilityAtomicFloat64AddEXT)
			|| !s_has_capability(spirv, count, (unsigned)SpvCapabilityAtomicFloat16MinMaxEXT)
			|| !s_has_capability(spirv, count, (unsigned)SpvCapabilityAtomicFloat32MinMaxEXT)
			|| !s_has_capability(spirv, count, (unsigned)SpvCapabilityAtomicFloat64MinMaxEXT)) {
		fputs("[atom-f] a float-atomic capability is missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(s_count_op(spirv, count, (unsigned)SpvOpAtomicFAddEXT) != 3
			|| s_count_op(spirv, count, (unsigned)SpvOpAtomicFMinEXT) != 3
			|| s_count_op(spirv, count, (unsigned)SpvOpAtomicFMaxEXT) != 3) {
		fputs("[atom-f] float add/min/max dispatch is wrong\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(s_first_wc(spirv, count, (unsigned)SpvOpAtomicFAddEXT) != 7
			|| s_first_wc(spirv, count, (unsigned)SpvOpAtomicFMinEXT) != 7
			|| s_first_wc(spirv, count, (unsigned)SpvOpAtomicFMaxEXT) != 7
			|| s_first_wc(spirv, count, (unsigned)SpvOpAtomicLoad) != 6
			|| s_first_wc(spirv, count, (unsigned)SpvOpAtomicStore) != 5
			|| s_first_wc(spirv, count, (unsigned)SpvOpAtomicExchange) != 7) {
		fputs("[atom-f] a float-atomic instruction has the wrong word count\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[atom-f] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
