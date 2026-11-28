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

/** `aclspv_matcvrt` ACROSS the component kinds.
 *
 * `SPV_EXT_cooperative_matrix_maintenance1` relaxes `Op[F,S,U]Convert` and the
 * `OpConvert*To*` family between two cooperative matrices: the component may
 * change kind as well as width, and the instruction names the direction —
 * `OpConvertFToS` float to signed integer, `OpConvertSToF` signed integer to
 * float. a conversion that changes only the USE — the components already
 * agree — stays `OpCooperativeMatrixConvertUseEXT`.
 * */
static const char* const s_lines[] = {
"typedef float f32;\n",
"typedef short i16;\n",
"typedef unsigned u32;\n",
"typedef f32 f32x4 __attribute__((ext_vector_type(4)));\n",
"typedef i16 i16x4 __attribute__((ext_vector_type(4)));\n",
"typedef u32 u32x4 __attribute__((ext_vector_type(4)));\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #2)\")))\n",
"    struct { f32x4 c[4]; } acc_f32;\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #0)\")))\n",
"    struct { i16x4 c[4]; } a_i16;\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #2)\")))\n",
"    struct { i16x4 c[4]; } acc_i16;\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #0)\")))\n",
"    struct { f32x4 c[4]; } a_f32;\n",
"acc_f32 aclspv_coopload_acc(const f32* p) __attribute__((overloadable));\n",
"void aclspv_coopstore_a(i16* p, a_i16 m) __attribute__((overloadable));\n",
"void aclspv_coopstore_f(f32* p, a_f32 m) __attribute__((overloadable));\n",
"a_i16 aclspv_matcvrt(acc_f32 m) __attribute__((overloadable));\n",
"acc_i16 aclspv_matcvrt(a_i16 m) __attribute__((overloadable));\n",
"a_f32 aclspv_matcvrt(acc_i16 m) __attribute__((overloadable));\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
"void t(\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) f32* in,\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) i16* out,\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) f32* outf\n",
") {\n",
"    acc_f32 f;\n",
"    a_i16 a;\n",
"    acc_i16 s;\n",
"    a_f32 af;\n",
"    f = aclspv_coopload_acc(in);\n",
"    a = aclspv_matcvrt(f);\n",
"    aclspv_coopstore_a(out, a);\n",
"    s = aclspv_matcvrt(a);\n",
"    af = aclspv_matcvrt(s);\n",
"    aclspv_coopstore_f(outf, af);\n",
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
	usrcfg.m_flag0		= ACLSPV_CTX_FLAG0_SYMBOL
		| ACLSPV_CTX_FLAG0_KILL_ON_DIAGNOSTICS;
	usrcfg.m_mdl_mem	= SpvMemoryModelVulkan;
	usrcfg.m_ver_spv	= aclspv_ver_spv(1, 6);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[matrix-coop-cvrt-cross] init failed\n", stderr);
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
		fprintf(stderr, "[matrix-coop-cvrt-cross] compile failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	if(!spirv) {
		fputs("[matrix-coop-cvrt-cross] compile produced no spir-v\n", stderr);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[matrix-coop-cvrt-cross] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(fp) {
			fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
			fclose(fp);
		}
	}

	printf("f2s %u s2f %u\n"
			, s_count_op(spirv, count, (unsigned)SpvOpConvertFToS)
			, s_count_op(spirv, count, (unsigned)SpvOpConvertSToF));

	/** float -> signed integer, and signed integer -> float. */
	if(!s_count_op(spirv, count, (unsigned)SpvOpConvertFToS)) {
		fputs("[matrix-coop-cvrt-cross] the float-to-int conversion is missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_count_op(spirv, count, (unsigned)SpvOpConvertSToF)) {
		fputs("[matrix-coop-cvrt-cross] the int-to-float conversion is missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[matrix-coop-cvrt-cross] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
