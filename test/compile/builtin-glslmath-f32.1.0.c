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

/** every f32 scalar GLSL.std.450 builtin clang offers, in one function. */
static const char* const s_lines[] = {
	"typedef float f32;\n",
	"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
	"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
	"void t(\n",
	"    __attribute__((annotate(\"aclspv_storage_class(1)\"))) f32* in,\n",
	"    __attribute__((annotate(\"aclspv_storage_class(3)\"))) f32* out\n",
	") {\n",
	"    f32 ip;\n",
	"    int e;\n",
	"    *out = __builtin_roundf(*in);\n",
	"    *out = __builtin_roundevenf(*in);\n",
	"    *out = __builtin_truncf(*in);\n",
	"    *out = __builtin_fabsf(*in);\n",
	"    *out = __builtin_floorf(*in);\n",
	"    *out = __builtin_ceilf(*in);\n",
	"    *out = __builtin_sinf(*in);\n",
	"    *out = __builtin_cosf(*in);\n",
	"    *out = __builtin_tanf(*in);\n",
	"    *out = __builtin_asinf(*in);\n",
	"    *out = __builtin_acosf(*in);\n",
	"    *out = __builtin_atanf(*in);\n",
	"    *out = __builtin_sinhf(*in);\n",
	"    *out = __builtin_coshf(*in);\n",
	"    *out = __builtin_tanhf(*in);\n",
	"    *out = __builtin_asinhf(*in);\n",
	"    *out = __builtin_acoshf(*in);\n",
	"    *out = __builtin_atanhf(*in);\n",
	"    *out = __builtin_atan2f(*in, *in);\n",
	"    *out = __builtin_powf(*in, *in);\n",
	"    *out = __builtin_expf(*in);\n",
	"    *out = __builtin_logf(*in);\n",
	"    *out = __builtin_exp2f(*in);\n",
	"    *out = __builtin_log2f(*in);\n",
	"    *out = __builtin_sqrtf(*in);\n",
	"    *out = __builtin_fminf(*in, *in);\n",
	"    *out = __builtin_fmaxf(*in, *in);\n",
	"    *out = __builtin_fminimum_numf(*in, *in);\n",
	"    *out = __builtin_fmaximum_numf(*in, *in);\n",
	"    *out = __builtin_fmaf(*in, *in, *in);\n",
	"    *out = __builtin_ldexpf(*in, 2);\n",
	"    *out = __builtin_scalbnf(*in, 3);\n",
	"    *out = __builtin_frexpf(*in, &e);\n",
	"    *out = __builtin_modff(*in, &ip);\n",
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
		{ ACLTEST_GLSL_SIN,		1, "Sin" },
		{ ACLTEST_GLSL_COS,		1, "Cos" },
		{ ACLTEST_GLSL_TAN,		1, "Tan" },
		{ ACLTEST_GLSL_ASIN,		1, "Asin" },
		{ ACLTEST_GLSL_ACOS,		1, "Acos" },
		{ ACLTEST_GLSL_ATAN,		1, "Atan" },
		{ ACLTEST_GLSL_SINH,		1, "Sinh" },
		{ ACLTEST_GLSL_COSH,		1, "Cosh" },
		{ ACLTEST_GLSL_TANH,		1, "Tanh" },
		{ ACLTEST_GLSL_ASINH,		1, "Asinh" },
		{ ACLTEST_GLSL_ACOSH,		1, "Acosh" },
		{ ACLTEST_GLSL_ATANH,		1, "Atanh" },
		{ ACLTEST_GLSL_ATAN2,		1, "Atan2" },
		{ ACLTEST_GLSL_POW,		1, "Pow" },
		{ ACLTEST_GLSL_EXP,		1, "Exp" },
		{ ACLTEST_GLSL_LOG,		1, "Log" },
		{ ACLTEST_GLSL_EXP2,		1, "Exp2" },
		{ ACLTEST_GLSL_LOG2,		1, "Log2" },
		{ ACLTEST_GLSL_SQRT,		1, "Sqrt" },
		{ ACLTEST_GLSL_FMIN,		1, "FMin" },
		{ ACLTEST_GLSL_FMAX,		1, "FMax" },
		{ ACLTEST_GLSL_NMIN,		1, "NMin" },
		{ ACLTEST_GLSL_NMAX,		1, "NMax" },
		{ ACLTEST_GLSL_FMA,		1, "Fma" },
		{ ACLTEST_GLSL_LDEXP,		2, "Ldexp" },
		{ ACLTEST_GLSL_FREXP,		1, "Frexp" },
		{ ACLTEST_GLSL_MODF,		1, "Modf" }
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
		fprintf(stderr, "[glslmath-f32] compile failed: %d\n", (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[glslmath-f32] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!stats.m_targets_ok) {
		fputs("[glslmath-f32] a branch target is missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	for(i = 0; i < sizeof(EXPECT) / sizeof(EXPECT[0]); ++i) {
		const unsigned N = acltest_spirv_count_extinst(
				spirv, count, EXPECT[i].m_inst);

		if(N != EXPECT[i].m_count) {
			fprintf(stderr
					, "[glslmath-f32] %s: %u instructions, expected %u\n"
					, EXPECT[i].m_name, N, EXPECT[i].m_count);
			free(spirv);
			return EXIT_FAILURE;
		}
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[glslmath-f32] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
