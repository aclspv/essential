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

/** every foldable f32 scalar literal in the GLSL.std.450 family. no
 * OpExtInst may survive: a constant context cannot carry one. */
static const char* const s_lines[] = {
	"typedef float f32;\n",
	"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
	"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
	"void t(\n",
	"    __attribute__((annotate(\"aclspv_storage_class(3)\"))) f32* out\n",
	") {\n",
	"    *out = __builtin_roundf(0.5f);\n",
	"    *out = __builtin_roundevenf(0.5f);\n",
	"    *out = __builtin_truncf(0.5f);\n",
	"    *out = __builtin_fabsf(-0.5f);\n",
	"    *out = __builtin_floorf(0.5f);\n",
	"    *out = __builtin_ceilf(0.5f);\n",
	"    *out = __builtin_sinf(0.5f);\n",
	"    *out = __builtin_cosf(0.5f);\n",
	"    *out = __builtin_tanf(0.5f);\n",
	"    *out = __builtin_asinf(0.5f);\n",
	"    *out = __builtin_acosf(0.5f);\n",
	"    *out = __builtin_atanf(0.5f);\n",
	"    *out = __builtin_sinhf(0.5f);\n",
	"    *out = __builtin_coshf(0.5f);\n",
	"    *out = __builtin_tanhf(0.5f);\n",
	"    *out = __builtin_asinhf(0.5f);\n",
	"    *out = __builtin_acoshf(1.5f);\n",
	"    *out = __builtin_atanhf(0.5f);\n",
	"    *out = __builtin_atan2f(0.5f, 0.25f);\n",
	"    *out = __builtin_powf(0.5f, 0.5f);\n",
	"    *out = __builtin_expf(0.5f);\n",
	"    *out = __builtin_logf(0.5f);\n",
	"    *out = __builtin_exp2f(0.5f);\n",
	"    *out = __builtin_log2f(0.5f);\n",
	"    *out = __builtin_sqrtf(0.5f);\n",
	"    *out = __builtin_fminf(0.5f, 0.25f);\n",
	"    *out = __builtin_fmaxf(0.5f, 0.25f);\n",
	"    *out = __builtin_fminimum_numf(0.5f, 0.25f);\n",
	"    *out = __builtin_fmaximum_numf(0.5f, 0.25f);\n",
	"    *out = __builtin_fmaf(0.5f, 0.5f, 0.25f);\n",
	"    *out = __builtin_elementwise_sin(0.5f);\n",
	"    *out = __builtin_elementwise_pow(0.5f, 0.5f);\n",
	"    *out = __builtin_elementwise_fma(0.5f, 0.5f, 0.25f);\n",
	"}\n",
};
static char s_src[4096];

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

	RET = dbg_aclspv_compile(files, 2, ARG, 1, &count, &spirv, 0,
			ACLSPV_CTX_FLAG0_SYMBOL);

	printf("aclspv_compile: %d\n", (int)RET);

	if(RET != ACLSPV_COMPILE_OK || !spirv) {
		fprintf(stderr, "[glslmath-literal] compile failed: %d\n", (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[glslmath-literal] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	printf("inst=%u extinst=%u targets_ok=%d\n",
			stats.m_num_inst, stats.m_num_extinst, stats.m_targets_ok);

	if(stats.m_num_extinst || !stats.m_targets_ok) {
		fputs("[glslmath-literal] literal math was not folded\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[glslmath-literal] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
