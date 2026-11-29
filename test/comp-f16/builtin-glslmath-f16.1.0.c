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

/** every f16 scalar GLSL.std.450 builtin clang offers, plus three vector
 * elementwise spellings that must keep the f16 component type. */
static const char* const s_lines[] = {
	"typedef _Float16 f16;\n",
	"typedef f16 __attribute__((ext_vector_type(4))) f16x4;\n",
	"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
	"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
	"void t(\n",
	"    __attribute__((annotate(\"aclspv_storage_class(1)\"))) f16* in,\n",
	"    __attribute__((annotate(\"aclspv_storage_class(1)\"))) f16x4* vin,\n",
	"    __attribute__((annotate(\"aclspv_storage_class(3)\"))) f16* out,\n",
	"    __attribute__((annotate(\"aclspv_storage_class(3)\"))) f16x4* vout\n",
	") {\n",
	"    int e;\n",
	"    *out = __builtin_roundf16(*in);\n",
	"    *out = __builtin_roundevenf16(*in);\n",
	"    *out = __builtin_truncf16(*in);\n",
	"    *out = __builtin_fabsf16(*in);\n",
	"    *out = __builtin_floorf16(*in);\n",
	"    *out = __builtin_ceilf16(*in);\n",
	"    *out = __builtin_sinf16(*in);\n",
	"    *out = __builtin_cosf16(*in);\n",
	"    *out = __builtin_tanf16(*in);\n",
	"    *out = __builtin_asinf16(*in);\n",
	"    *out = __builtin_acosf16(*in);\n",
	"    *out = __builtin_atanf16(*in);\n",
	"    *out = __builtin_sinhf16(*in);\n",
	"    *out = __builtin_coshf16(*in);\n",
	"    *out = __builtin_tanhf16(*in);\n",
	"    *out = __builtin_atan2f16(*in, *in);\n",
	"    *out = __builtin_powf16(*in, *in);\n",
	"    *out = __builtin_expf16(*in);\n",
	"    *out = __builtin_logf16(*in);\n",
	"    *out = __builtin_exp2f16(*in);\n",
	"    *out = __builtin_log2f16(*in);\n",
	"    *out = __builtin_sqrtf16(*in);\n",
	"    *out = __builtin_fminf16(*in, *in);\n",
	"    *out = __builtin_fmaxf16(*in, *in);\n",
	"    *out = __builtin_fminimum_numf16(*in, *in);\n",
	"    *out = __builtin_fmaximum_numf16(*in, *in);\n",
	"    *out = __builtin_fmaf16(*in, *in, *in);\n",
	"    *out = __builtin_ldexpf16(*in, 2);\n",
	"    *out = __builtin_frexpf16(*in, &e);\n",
	"    *vout = __builtin_elementwise_sin(*vin);\n",
	"    *vout = __builtin_elementwise_sqrt(*vin);\n",
	"    *vout = __builtin_elementwise_fma(*vin, *vin, *vin);\n",
	"}\n",
};
static char s_src[4096];

struct s_expect {
	unsigned	m_inst;
	unsigned	m_count;
	const char*	m_name;
};

int main(void);

int main(void) {
	static const struct s_expect EXPECT[] = {
		{ ACLTEST_GLSL_ROUND,		1, "Round" },
		{ ACLTEST_GLSL_ROUND_EVEN,	1, "RoundEven" },
		{ ACLTEST_GLSL_TRUNC,		1, "Trunc" },
		{ ACLTEST_GLSL_FABS,		1, "FAbs" },
		{ ACLTEST_GLSL_FLOOR,		1, "Floor" },
		{ ACLTEST_GLSL_CEIL,		1, "Ceil" },
		{ ACLTEST_GLSL_SIN,		2, "Sin" },
		{ ACLTEST_GLSL_COS,		1, "Cos" },
		{ ACLTEST_GLSL_TAN,		1, "Tan" },
		{ ACLTEST_GLSL_ASIN,		1, "Asin" },
		{ ACLTEST_GLSL_ACOS,		1, "Acos" },
		{ ACLTEST_GLSL_ATAN,		1, "Atan" },
		{ ACLTEST_GLSL_SINH,		1, "Sinh" },
		{ ACLTEST_GLSL_COSH,		1, "Cosh" },
		{ ACLTEST_GLSL_TANH,		1, "Tanh" },
		{ ACLTEST_GLSL_ATAN2,		1, "Atan2" },
		{ ACLTEST_GLSL_POW,		1, "Pow" },
		{ ACLTEST_GLSL_EXP,		1, "Exp" },
		{ ACLTEST_GLSL_LOG,		1, "Log" },
		{ ACLTEST_GLSL_EXP2,		1, "Exp2" },
		{ ACLTEST_GLSL_LOG2,		1, "Log2" },
		{ ACLTEST_GLSL_SQRT,		2, "Sqrt" },
		{ ACLTEST_GLSL_FMIN,		1, "FMin" },
		{ ACLTEST_GLSL_FMAX,		1, "FMax" },
		{ ACLTEST_GLSL_NMIN,		1, "NMin" },
		{ ACLTEST_GLSL_NMAX,		1, "NMax" },
		{ ACLTEST_GLSL_FMA,		2, "Fma" },
		{ ACLTEST_GLSL_LDEXP,		1, "Ldexp" },
		{ ACLTEST_GLSL_FREXP,		1, "Frexp" }
	};

	struct CXUnsavedFile	files[2];
	const char*		ARG[] = {"main.c"};
	aclspv_compile_t	RET;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	acltest_spirv_stats	stats;
	size_t			i;

	acltestcfg();
	acltest_concat(s_src, s_lines, (unsigned)(sizeof(s_lines) / sizeof(s_lines[0])));

	files[0].Contents	= s_src;
	files[0].Filename	= "main.c";
	files[0].Length		= (unsigned long)strlen(s_src);

	files[1].Contents	= s_oclbase;
	files[1].Filename	= "opencl-c-base.h";
	files[1].Length		= sizeof(s_oclbase) - 1;

	RET = dbg_aclspv_compile(files, 2, ARG, 1, &count, &spirv, 0,
			ACLSPV_CTX_FLAG0_SYMBOL);

	printf("aclspv_compile: %d\n", (int)RET);

	if(RET != ACLSPV_COMPILE_OK || !spirv) {
		fprintf(stderr, "[glslmath-f16] compile failed: %d\n", (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[glslmath-f16] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!stats.m_targets_ok) {
		fputs("[glslmath-f16] a branch target is missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	for(i = 0; i < sizeof(EXPECT) / sizeof(EXPECT[0]); ++i) {
		const unsigned N = acltest_spirv_count_extinst(
				spirv, count, EXPECT[i].m_inst);

		if(N != EXPECT[i].m_count) {
			fprintf(stderr
					, "[glslmath-f16] %s: %u instructions, expected %u\n"
					, EXPECT[i].m_name, N, EXPECT[i].m_count);
			free(spirv);
			return EXIT_FAILURE;
		}
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[glslmath-f16] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
