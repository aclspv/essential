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

#include <acltest/srcdir.h>
#include <acltest/compile.h>
#include <acltest/spirv.h>

/** integer arithmetic conversions.
 *
 * the shader exercises four C rules the carve layer has to keep:
 * bitwise ops stay integer (not typed `bool`), `bool & bool` promotes to
 * `int`, unsigned compares use the `U*` instructions, and mixed sign of the
 * same width (plus unary minus on an unsigned) resolves to unsigned.
 *
 * the module must validate (`spirv-val` rejects `OpBitwiseAnd %bool`), carry
 * the unsigned compare opcodes, and NOT carry the signed compare opcodes for
 * the unsigned comparisons, nor `OpSRem` for `u32 % 7u`.
 * */

/** the number of instructions with opcode `c_op`. */
static unsigned s_count_op(const aclspv_wrd_t* rd, aclspv_wrdcount_t c, unsigned c_op) {
	aclspv_wrdcount_t	i = 5;
	unsigned		n = 0;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);
		const unsigned op = (unsigned)(rd[i] & 0xffff);

		if(!wc || i + wc > c)
			return n;

		if(op == c_op)
			++n;

		i += wc;
	}

	return n;
}

#define	CHECK(cond, msg)	do { \
	if(!(cond)) { \
		fprintf(stderr, "[int-arith] %s\n", msg); \
		free(spirv); \
		return EXIT_FAILURE; \
	} \
} while(0)

int main(void) {
	const char*		ARG[] = {__ACLSPV_RSC_DIR "/test/compile/int-arith.c"};
	aclspv_compile_t	RET;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	acltest_spirv_stats	stats;

	RET = dbg_aclspv_compile_src(ARG[0], &count
			, &spirv
			, 0
			, ACLSPV_CTX_FLAG0_SYMBOL);

	printf("aclspv_compile: %d\n", (int)RET);
	printf("output spirv: %p, %u\n", (void*)spirv, count);

	if(RET != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[int-arith] compile failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	if(!spirv) {
		fputs("[int-arith] compile produced no spir-v\n", stderr);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[int-arith] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	printf("bitand %u bitor %u bitxor %u uless %u ugreater %u srem %u umod %u snegate %u\n"
			, s_count_op(spirv, count, (unsigned)SpvOpBitwiseAnd)
			, s_count_op(spirv, count, (unsigned)SpvOpBitwiseOr)
			, s_count_op(spirv, count, (unsigned)SpvOpBitwiseXor)
			, s_count_op(spirv, count, (unsigned)SpvOpULessThan)
			, s_count_op(spirv, count, (unsigned)SpvOpUGreaterThan)
			, s_count_op(spirv, count, (unsigned)SpvOpSRem)
			, s_count_op(spirv, count, (unsigned)SpvOpUMod)
			, s_count_op(spirv, count, (unsigned)SpvOpSNegate));

	/* bitwise on integers: `& | ^` each appear at least once */
	CHECK(s_count_op(spirv, count, (unsigned)SpvOpBitwiseAnd) >= 1,
			"integer & missing (or typed bool)");
	CHECK(s_count_op(spirv, count, (unsigned)SpvOpBitwiseOr) >= 1,
			"integer | missing (or typed bool)");
	CHECK(s_count_op(spirv, count, (unsigned)SpvOpBitwiseXor) >= 1,
			"integer ^ missing (or typed bool)");

	/* unsigned compares: the U* opcodes must be present */
	CHECK(s_count_op(spirv, count, (unsigned)SpvOpULessThan) >= 1,
			"u32 < u32 did not emit OpULessThan");
	CHECK(s_count_op(spirv, count, (unsigned)SpvOpULessThanEqual) >= 1,
			"u32 <= u32 did not emit OpULessThanEqual");
	CHECK(s_count_op(spirv, count, (unsigned)SpvOpUGreaterThan) >= 1,
			"u32 > u32 did not emit OpUGreaterThan");
	CHECK(s_count_op(spirv, count, (unsigned)SpvOpUGreaterThanEqual) >= 1,
			"u32 >= u32 did not emit OpUGreaterThanEqual");

	/* `u32 % 7u` is unsigned: UMod, never SRem */
	CHECK(s_count_op(spirv, count, (unsigned)SpvOpUMod) >= 1,
			"u32 % 7u did not emit OpUMod");
	CHECK(s_count_op(spirv, count, (unsigned)SpvOpSRem) == 0,
			"u32 % 7u wrongly emitted OpSRem");

	/* unary minus on an unsigned operand stays unsigned */
	CHECK(s_count_op(spirv, count, (unsigned)SpvOpSNegate) >= 1,
			"unary minus on u32 did not emit OpSNegate");

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[int-arith] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
