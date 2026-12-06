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

#include <acltest/srcdir.h>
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
int main(void);

int main(void) {
	const char*		ARG[] = {__ACLSPV_RSC_DIR "/test/compile/atomic-int.1.0.c"};
	aclspv_compile_t	RET;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	acltest_spirv_stats	stats;
	unsigned		c_fn;
	unsigned		c_call;

	RET = dbg_aclspv_compile_src(ARG[0], &count, &spirv, 0, 0);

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
