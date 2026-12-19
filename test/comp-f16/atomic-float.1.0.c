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
int main(void);

int main(void) {
	const char*		ARG[] = {__ACLSPV_RSC_DIR "/test/comp-f16/atomic-float.1.0.c"};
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
