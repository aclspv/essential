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

/** `++i` and `i++` are DIFFERENT values, and both are integer-scalar only.
 *
 * the l-value is one integer scalar (`++` | `--` take nothing else, see
 * <<restriction,Restriction>>), so the lane has one shape to honour and two
 * answers to give:
 *
 *   `++i` | `--i`  -> the NEW value, and the increment is stored
 *   `i++` | `i--`  -> the OLD value, and the increment is still stored
 *
 * one `OpIAdd` | `OpISub` per operator, and one store of the incremented value.
 * */
static const char* const s_lines[] = {
"typedef int i32;\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
"void t(\n",
"    __attribute__((annotate(\"aclspv_storage_class(1)\"))) i32* in,\n",
"    __attribute__((annotate(\"aclspv_storage_class(3)\"))) i32* out\n",
") {\n",
"    i32 i = *in;\n",
"    i32 a = i++;\n",
"    i32 b = ++i;\n",
"    i32 c = i--;\n",
"    i32 d = --i;\n",
"    *out = a + b + c + d;\n",
"}\n",
};
static char s_src[2048];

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
		fputs("[incr-pre-post] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, files, 2, ARG, 1, 0);

	if(!CTX.m_err) {
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);
	}

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);

	printf("aclspv_compile: %d\n", (int)RET);
	printf("output spirv: %p, %u\n", (void*)spirv, count);

	if(RET != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[incr-pre-post] compile failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	if(!spirv) {
		fputs("[incr-pre-post] compile produced no spir-v\n", stderr);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[incr-pre-post] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	printf("iadd %u isub %u store %u\n"
			, s_count_op(spirv, count, (unsigned)SpvOpIAdd)
			, s_count_op(spirv, count, (unsigned)SpvOpISub)
			, s_count_op(spirv, count, (unsigned)SpvOpStore));

	/** two increments and two decrements: one instruction each, whichever
	 * side the operator sits on. the last add feeds `*out`. */
	if(s_count_op(spirv, count, (unsigned)SpvOpIAdd) < 3) {
		fputs("[incr-pre-post] the increments are missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(s_count_op(spirv, count, (unsigned)SpvOpISub) < 2) {
		fputs("[incr-pre-post] the decrements are missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[incr-pre-post] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
