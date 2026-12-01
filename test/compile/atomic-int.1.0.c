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
 * the integer atomic builtins (`aclspv_atom_*`):
 *
 *	load / store / exchange / compare-exchange / increment / decrement
 *	add / sub / min / max / and / or / xor
 *
 * this case pins the shapes and the type dispatch:
 *
 *   - the pointer is the first operand and is followed by the scope and
 *     memory-semantics constants, exactly as the SPIR-V instruction takes
 *     them (Pointer, Scope, Memory Semantics[, Unequal], Value(s));
 *   - `min` / `max` choose SMin/SMax for a signed pointee and UMin/UMax for
 *     an unsigned one;
 *   - 64-bit integer atomics add Int64Atomics;
 *   - the calls are lowered in place: the declared prototypes do not become
 *     imports.
 *
 * the semantics constants carry `WorkgroupMemory` (`0x100`): a Vulkan
 * module rejects a non-Relaxed order that names no storage-class semantics
 * bit.
 * the module is also handed to spirv-val by the test target.
 * */
static const char* const S_SRC_ATOM_INT[] = {
"typedef unsigned int u32;\n",
"typedef int i32;\n",
"typedef unsigned long u64;\n",
"typedef long i64;\n",
"#define ACQ (2 | 0x100)\n#define REL (4 | 0x100)\n#define AR (8 | 0x100)\n",
"u32 aclspv_atom_load(u32* p, u32 s, u32 m) __attribute__((overloadable));\n",
"u64 aclspv_atom_load(u64* p, u32 s, u32 m) __attribute__((overloadable));\n",
"void aclspv_atom_store(u32* p, u32 s, u32 m, u32 v) __attribute__((overloadable));\n",
"void aclspv_atom_store(u64* p, u32 s, u32 m, u64 v) __attribute__((overloadable));\n",
"u32 aclspv_atom_exchange(u32* p, u32 s, u32 m, u32 v) __attribute__((overloadable));\n",
"u32 aclspv_atom_compare_exchange(u32* p, u32 s, u32 me, u32 mu, u32 v, u32 c) __attribute__((overloadable));\n",
"u32 aclspv_atom_increment(u32* p, u32 s, u32 m) __attribute__((overloadable));\n",
"u32 aclspv_atom_decrement(u32* p, u32 s, u32 m) __attribute__((overloadable));\n",
"u32 aclspv_atom_add(u32* p, u32 s, u32 m, u32 v) __attribute__((overloadable));\n",
"u64 aclspv_atom_add(u64* p, u32 s, u32 m, u64 v) __attribute__((overloadable));\n",
"u32 aclspv_atom_sub(u32* p, u32 s, u32 m, u32 v) __attribute__((overloadable));\n",
"u32 aclspv_atom_min(u32* p, u32 s, u32 m, u32 v) __attribute__((overloadable));\n",
"i32 aclspv_atom_min(i32* p, u32 s, u32 m, i32 v) __attribute__((overloadable));\n",
"i64 aclspv_atom_min(i64* p, u32 s, u32 m, i64 v) __attribute__((overloadable));\n",
"u64 aclspv_atom_min(u64* p, u32 s, u32 m, u64 v) __attribute__((overloadable));\n",
"u32 aclspv_atom_max(u32* p, u32 s, u32 m, u32 v) __attribute__((overloadable));\n",
"i32 aclspv_atom_max(i32* p, u32 s, u32 m, i32 v) __attribute__((overloadable));\n",
"i64 aclspv_atom_max(i64* p, u32 s, u32 m, i64 v) __attribute__((overloadable));\n",
"u64 aclspv_atom_max(u64* p, u32 s, u32 m, u64 v) __attribute__((overloadable));\n",
"u64 aclspv_atom_compare_exchange(u64* p, u32 s, u32 me, u32 mu, u64 v, u64 c) __attribute__((overloadable));\n",
"u32 aclspv_atom_and(u32* p, u32 s, u32 m, u32 v) __attribute__((overloadable));\n",
"u32 aclspv_atom_or(u32* p, u32 s, u32 m, u32 v) __attribute__((overloadable));\n",
"u32 aclspv_atom_xor(u32* p, u32 s, u32 m, u32 v) __attribute__((overloadable));\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1, 1, 1)\")))\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"void t_atom_int(\n",
"    __attribute__((annotate(\"aclspv_storage_class(4)\"))) u32* w32,\n",
"    __attribute__((annotate(\"aclspv_storage_class(4)\"))) u64* w64,\n",
"    __attribute__((annotate(\"aclspv_storage_class(4)\"))) i32* wi32,\n",
"    __attribute__((annotate(\"aclspv_storage_class(4)\"))) i64* wi64\n",
") {\n",
"    u32 v32 = aclspv_atom_load(w32, 2, ACQ);\n",
"    aclspv_atom_store(w32, 2, REL, v32);\n",
"    u32 x32 = aclspv_atom_exchange(w32, 2, AR, v32);\n",
"    u32 c32 = aclspv_atom_compare_exchange(w32, 2, AR, ACQ, v32, x32);\n",
"    u32 in32 = aclspv_atom_increment(w32, 2, AR);\n",
"    u32 de32 = aclspv_atom_decrement(w32, 2, AR);\n",
"    u32 ad32 = aclspv_atom_add(w32, 2, AR, v32);\n",
"    u32 su32 = aclspv_atom_sub(w32, 2, AR, v32);\n",
"    u32 umn32 = aclspv_atom_min(w32, 2, AR, v32);\n",
"    u32 umx32 = aclspv_atom_max(w32, 2, AR, v32);\n",
"    u32 an32 = aclspv_atom_and(w32, 2, AR, v32);\n",
"    u32 or32 = aclspv_atom_or(w32, 2, AR, v32);\n",
"    u32 xo32 = aclspv_atom_xor(w32, 2, AR, v32);\n",
"    i32 smn32 = aclspv_atom_min(wi32, 2, AR, v32);\n",
"    i32 smx32 = aclspv_atom_max(wi32, 2, AR, v32);\n",
"    u64 v64 = aclspv_atom_load(w64, 2, ACQ);\n",
"    aclspv_atom_store(w64, 2, REL, v64);\n",
"    u64 ad64 = aclspv_atom_add(w64, 2, AR, v64);\n",
"    i64 smn64 = aclspv_atom_min(wi64, 2, AR, v64);\n",
"    u64 cmn64 = aclspv_atom_min(w64, 2, AR, v64);\n",
"    i64 smx64 = aclspv_atom_max(wi64, 2, AR, v64);\n",
"    u64 cmx64 = aclspv_atom_max(w64, 2, AR, v64);\n",
"    u64 cc64 = aclspv_atom_compare_exchange(w64, 2, AR, ACQ, v64, ad64);\n",
"    aclspv_atom_add(w32, 2, AR, v32);\n",
"    aclspv_atom_add(w32, 2, AR, v32);\n",

"    *w32 = c32 + in32 + de32 + ad32 + su32 + umn32 + umx32;\n",
"    *w32 = *w32 + an32 + or32 + xo32 + (u32)smn32 + (u32)smx32;\n",
"    *w64 = ad64 + cmn64 + cmx64 + cc64 + (u64)smn64 + (u64)smx64;\n",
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

/** true when the module carries the capability. */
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

	src = s_join(S_SRC_ATOM_INT, sizeof(S_SRC_ATOM_INT) / sizeof(S_SRC_ATOM_INT[0]));
	if(!src) {
		fputs("[atom-int] cannot join the source\n", stderr);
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
		fprintf(stderr, "[atom-int] compile failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	if(!spirv) {
		fputs("[atom-int] compile produced no spir-v\n", stderr);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[atom-int] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	c_fn = s_count_op(spirv, count, (unsigned)SpvOpFunction);
	c_call = s_count_op(spirv, count, (unsigned)SpvOpFunctionCall);

	if(c_fn != 1 || c_call != 0) {
		fprintf(stderr, "[atom-int] functions %u, calls %u; expected 1 and 0\n"
				, c_fn, c_call);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_has_capability(spirv, count, (unsigned)SpvCapabilityInt64Atomics)) {
		fputs("[atom-int] no Int64Atomics capability\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	/** the load is [op][type][result][pointer][scope][semantics] = 6 words;
	 * the store is [op][pointer][scope][semantics][value] = 5; compare-
	 * exchange is [op][type][result][pointer][scope][equal][unequal]
	 * [value][comparator] = 9. */
	if(s_first_wc(spirv, count, (unsigned)SpvOpAtomicLoad) != 6
			|| s_first_wc(spirv, count, (unsigned)SpvOpAtomicStore) != 5
			|| s_first_wc(spirv, count, (unsigned)SpvOpAtomicIIncrement) != 6
			|| s_first_wc(spirv, count, (unsigned)SpvOpAtomicCompareExchange) != 9
			|| s_count_op(spirv, count, (unsigned)SpvOpAtomicCompareExchange) != 2) {
		fputs("[atom-int] an atomic instruction has the wrong word count\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	/** the two identical, unused calls above must stay two instructions:
	 * an atomic is never deduplicated and is never dropped for an unused
	 * result. with the used 32-bit and 64-bit adds, that is four. */
	if(s_count_op(spirv, count, (unsigned)SpvOpAtomicIAdd) != 4) {
		fputs("[atom-int] identical atomic adds were folded or dropped\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(s_count_op(spirv, count, (unsigned)SpvOpAtomicSMin) != 2
			|| s_count_op(spirv, count, (unsigned)SpvOpAtomicUMin) != 2
			|| s_count_op(spirv, count, (unsigned)SpvOpAtomicSMax) != 2
			|| s_count_op(spirv, count, (unsigned)SpvOpAtomicUMax) != 2) {
		fputs("[atom-int] signed/unsigned min/max dispatch is wrong\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[atom-int] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
