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

/** `++` | `--` take an INTEGER SCALAR, and nothing else.
 *
 *  - a FLOAT has no increment in spir-v: `OpIAdd` is integer arithmetic, and
 *    there is no `OpFInc`.
 *  - a VECTOR has none either, in c OR in spir-v: `++v` is a c type error, and
 *    a matrix column is a vector, so `++m.<member>[i]` is one too.
 *
 * the increment lane is where either would be accepted if the frontend ever let
 * it through, so the rule is enforced there as well — loudly.
 * */
static const char* const s_head[] = {
"typedef float f32;\n",
"typedef int i4 __attribute__((ext_vector_type(4)));\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
"void t(\n",
"    __attribute__((annotate(\"aclspv_storage_class(1)\"))) f32* in,\n",
"    __attribute__((annotate(\"aclspv_storage_class(3)\"))) f32* out\n",
") {\n",
"    f32 f = *in;\n",
"    i4 v;\n",
"    *out = 0.0f;\n",
"    v = v;\n",
};

static const char* const K_FLOAT[] = {
"    ++f;\n",
"}\n",
};

static const char* const K_VEC[] = {
"    ++v;\n",
"}\n",
};

static char s_src[2048];

static aclspv_compile_t s_build(
		const char* const*	c_kernel
		, unsigned		c_n
		, const aclspv_bool_t	c_kill
		) {
	struct CXUnsavedFile	files[2];
	const char*		ARG[] = {"main.c"};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	aclspv_compile_t	RET;
	unsigned		i;

	acltestcfg();
	acltest_concat(s_src, s_head, (unsigned)(sizeof(s_head) / sizeof(s_head[0])));

	for(i = 0; i < c_n; ++i)
		strcat(s_src, c_kernel[i]);

	files[0].Contents	= s_src;
	files[0].Filename	= "main.c";
	files[0].Length		= (unsigned long)strlen(s_src);

	files[1].Contents	= s_oclbase;
	files[1].Filename	= "opencl-c-base.h";
	files[1].Length		= sizeof(s_oclbase) - 1;

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0		= ACLSPV_CTX_FLAG0_SYMBOL
		| (c_kill
			? (aclspv_wrd_t)ACLSPV_CTX_FLAG0_KILL_ON_DIAGNOSTICS
			: (aclspv_wrd_t)0);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[incr-scalar] init failed\n", stderr);
		return ACLSPV_COMPILE_PRM_INVAL_NIL;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, files, 2, ARG, 1, 0);

	if(!CTX.m_err)
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);
	free(spirv);

	return RET;
}

int main(void) {
	aclspv_compile_t RET;

	/** a float scalar: the increment lane refuses it. */
	RET = s_build(K_FLOAT, (unsigned)(sizeof(K_FLOAT) / sizeof(K_FLOAT[0])), 0);
	printf("aclspv_compile float: %d\n", (int)RET);

	if(!RET) {
		fputs("[incr-scalar] a float was incremented\n", stderr);
		return EXIT_FAILURE;
	}

	/** a vector: c rejects `++v` itself, so the frontend is asked. */
	RET = s_build(K_VEC, (unsigned)(sizeof(K_VEC) / sizeof(K_VEC[0])), 1);
	printf("aclspv_compile vector: %d\n", (int)RET);

	if(!RET) {
		fputs("[incr-scalar] a vector was incremented\n", stderr);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
