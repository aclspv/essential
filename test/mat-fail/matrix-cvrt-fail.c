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

/** `aclspv_matcvrt` only re-types a matrix.
 *
 * the call is an identity when the two c matrix types name one SPIR-V matrix
 * type. a pair that differs in the type — here 4 columns against 3 — would need
 * a real conversion, which the call does not define: it must be rejected
 * loudly rather than silently changing the shape of the value.
 *
 * the memory major order is NOT part of the type: it belongs to the
 * declaration that stores the matrix, so it does not enter this check.
 *
 * this is the negative counterpart of test/mat: it asserts the rejection, so
 * it writes no module.
 * */
static const char* const s_ok[] = {
"typedef float f4 __attribute__((ext_vector_type(4)));\n",
"typedef __attribute__((annotate(\"aclspv_colmgr\")))\n",
"    struct { f4 m_col[4]; } f32x4x4;\n",
"typedef __attribute__((annotate(\"aclspv_colmgr\")))\n",
"    struct { f4 col[4]; } f32x4x4_alt;\n",
"f32x4x4_alt aclspv_matcvrt(f32x4x4) __attribute__((overloadable));\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
"void t(\n",
"    __attribute__((annotate(\"aclspv_storage_class(1)\"))) f4* in,\n",
"    __attribute__((annotate(\"aclspv_storage_class(3)\"))) f4* out\n",
") {\n",
"    f32x4x4 m;\n",
"    f32x4x4_alt n;\n",
"    m.m_col[0] = *in;\n",
"    n = aclspv_matcvrt(m);\n",
"    *out = n.col[0];\n",
"}\n",
};
static const char* const s_bad_shape[] = {
"typedef float f4 __attribute__((ext_vector_type(4)));\n",
"typedef __attribute__((annotate(\"aclspv_colmgr\")))\n",
"    struct { f4 m_col[4]; } f32x4x4;\n",
"typedef __attribute__((annotate(\"aclspv_colmgr\")))\n",
"    struct { f4 col[3]; } f32x4x3;\n",
"f32x4x3 aclspv_matcvrt(f32x4x4) __attribute__((overloadable));\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
"void t(\n",
"    __attribute__((annotate(\"aclspv_storage_class(1)\"))) f4* in,\n",
"    __attribute__((annotate(\"aclspv_storage_class(3)\"))) f4* out\n",
") {\n",
"    f32x4x4 m;\n",
"    f32x4x3 n;\n",
"    m.m_col[0] = *in;\n",
"    n = aclspv_matcvrt(m);\n",
"    *out = n.col[0];\n",
"}\n",
};
static char s_line[2048];

/** concatenate one line table into `c_out`. */
static const char* s_mk(
		char* ae2f_restrict			c_out,
		const char* const*	rd_lines,
		unsigned				c_num_line
		) {
	unsigned	i;

	ae2f_ifezerr(c_out) return 0;

	c_out[0] = 0;

	for(i = 0; i < c_num_line; ++i) {
		strcat(c_out, rd_lines[i]);
	}

	return c_out;
}

static aclspv_compile_t s_compile(
		const char*			c_src,
		aclspv_wrdcount_t* ae2f_restrict	wr_count
		) {
	struct CXUnsavedFile	files[2];
	const char*		ARG[] = {"main.c"};
	aclspv_wrd_t*		spirv = 0;
	aclspv_compile_t	RET;

	files[0].Contents	= c_src;
	files[0].Filename	= "main.c";
	files[0].Length		= (unsigned long)strlen(c_src);

	files[1].Contents	= s_oclbase;
	files[1].Filename	= "opencl-c-base.h";
	files[1].Length		= sizeof(s_oclbase) - 1;

	RET = dbg_aclspv_compile(
			files
			, 2
			, ARG
			, 1
			, wr_count
			, &spirv
			, 0
			, 0
			);

	free(spirv);

	return RET;
}

int main(void);

int main(void) {
	aclspv_wrdcount_t	count = 0;
	aclspv_compile_t	RET_OK;
	aclspv_compile_t	RET_BAD;

	acltestcfg();

	/** the identity conversion compiles. */
	RET_OK = s_compile(
			s_mk(s_line, s_ok, (unsigned)(sizeof(s_ok) / sizeof(s_ok[0])))
			, &count);

	printf("identity compile: %d (%u words)\n", (int)RET_OK, (unsigned)count);

	if(!(RET_OK == ACLSPV_COMPILE_OK && count)) {
		fprintf(stderr, "[matrix-cvrt-fail] the identity conversion was rejected: %d\n"
				, (int)RET_OK);
		return EXIT_FAILURE;
	}

	/** a shape mismatch must be rejected loudly. */
	RET_BAD = s_compile(
			s_mk(s_line, s_bad_shape, (unsigned)(sizeof(s_bad_shape) / sizeof(s_bad_shape[0])))
			, &count);

	printf("shape mismatch compile: %d\n", (int)RET_BAD);

	if(RET_BAD == ACLSPV_COMPILE_OK) {
		fputs("[matrix-cvrt-fail] a matrix conversion across SPIR-V shapes was accepted\n", stderr);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
