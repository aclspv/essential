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

#include <acltest/onefile.h>
#include <acltest/compile.h>
#include <acltest/spirv.h>

/** the matrix products, and the diagonal conversions.
 *
 * `aclspv_matmul` is matrix x matrix, `_mv` is matrix x vector and `_vm` is
 * vector x matrix; the carve reads the opcode off the operand types. a
 * scalar or a vector assigned to a matrix fills the diagonal.
 * */
static const char* const s_lines[] = {
"typedef float f4 __attribute__((ext_vector_type(4)));\n",
"typedef __attribute__((annotate(\"aclspv_colmgr\")))\n",
"    struct { f4 m_col[4]; } f32x4x4;\n",
"f32x4x4 aclspv_matmul(f32x4x4, f32x4x4) __attribute__((overloadable));\n",
"f4 aclspv_matmul(f32x4x4, f4) __attribute__((overloadable));\n",
"f4 aclspv_matmul(f4, f32x4x4) __attribute__((overloadable));\n"
"f32x4x4 aclspv_matdiag(f4) __attribute__((overloadable));\n"
"f32x4x4 aclspv_matdiag(float) __attribute__((overloadable));\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
"void t(\n",
"    __attribute__((annotate(\"aclspv_storage_class(1)\"))) f4* in,\n",
"    __attribute__((annotate(\"aclspv_storage_class(3)\"))) f4* out\n",
") {\n",
"    f32x4x4 a;\n",
"    f32x4x4 b;\n",
"    f32x4x4 c;\n",
"    f4 v;\n",
"    a = aclspv_matdiag(*in);\n",
"    b = aclspv_matdiag(1.0f);\n",
"    v = aclspv_matmul(a, *in);\n",
"    v = v + aclspv_matmul(*in, b);\n",
"    c = aclspv_matmul(a, b);\n",
"    *out = v + c.m_col[1];\n",
"}\n",
};
static char s_src[2048];

/** 1 when an instruction `c_op` exists. */
static int s_has_op(const aclspv_wrd_t* rd, aclspv_wrdcount_t c, unsigned c_op) {
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);
		const unsigned op = (unsigned)(rd[i] & 0xffff);

		if(!wc || i + wc > c)
			return 0;

		if(op == c_op)
			return 1;

		i += wc;
	}

	return 0;
}

int main(void);

int main(void) {
	struct CXUnsavedFile	files[2];
	const char*		ARG[] = {"main.c"};
	aclspv_compile_t	RET;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	acltest_spirv_stats	stats;

	acltestcfg();
	acltest_concat(s_src, s_lines, (unsigned)(sizeof(s_lines) / sizeof(s_lines[0])));

	files[0].Contents	= s_src;
	files[0].Filename	= "main.c";
	files[0].Length		= (unsigned long)strlen(s_src);

	files[1].Contents	= s_oclbase;
	files[1].Filename	= "opencl-c-base.h";
	files[1].Length		= sizeof(s_oclbase) - 1;

	RET = dbg_aclspv_compile(
			files
			, 2
			, ARG
			, 1
			, &count
			, &spirv
			, 0
			, ACLSPV_CTX_FLAG0_SYMBOL
			);

	printf("aclspv_compile: %d\n", (int)RET);
	printf("output spirv: %p, %u\n", (void*)spirv, count);

	if(RET != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[matrix-mul] compile failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	if(!spirv) {
		fputs("[matrix-mul] compile produced no spir-v\n", stderr);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[matrix-mul] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_has_op(spirv, count, (unsigned)SpvOpMatrixTimesMatrix)) {
		fputs("[matrix-mul] aclspv_matmul is not an OpMatrixTimesMatrix\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_has_op(spirv, count, (unsigned)SpvOpMatrixTimesVector)) {
		fputs("[matrix-mul] aclspv_matmul(matrix, vector) is not an OpMatrixTimesVector\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_has_op(spirv, count, (unsigned)SpvOpCompositeInsert)) {
		fputs("[matrix-mul] the diagonal build is not an OpCompositeInsert\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_has_op(spirv, count, (unsigned)SpvOpVectorTimesMatrix)) {
		fputs("[matrix-mul] aclspv_matmul(vector, matrix) is not an OpVectorTimesMatrix\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[matrix-mul] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
