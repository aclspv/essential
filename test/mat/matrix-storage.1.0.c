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

/** a matrix in PushConstant and in Workgroup storage.
 *
 * both are entry point ARGUMENTS, the way the language spells those two
 * namespaces: a pointer parameter whose storage class says PushConstant or
 * Workgroup. the column read is a member view over the pointee, the same lane a
 * buffer takes. a matrix is only excluded from being an interface variable
 * itself — it is not an entry point argument TYPE — and these two namespaces
 * are ordinary storage.
 * */
static const char* const s_head[] = {
"typedef float f3 __attribute__((ext_vector_type(3)));\n",
"typedef __attribute__((annotate(\"aclspv_colmgr\")))\n",
"    struct { f3 c[3]; } m3;\n",
"struct h3 { m3 m; };\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
};

static const char* const s_push[] = {
"void t(\n",
"    __attribute__((annotate(\"aclspv_storage_class(9)\"))) struct h3* pc\n",
"    , __attribute__((annotate(\"aclspv_storage_class(3)\"))) f3* out\n",
") {\n",
"    *out = pc->m.c[0];\n",
"}\n",
};

static const char* const s_work[] = {
"void t(\n",
"    __attribute__((annotate(\"aclspv_storage_class(4)\"))) struct h3* wg\n",
"    , __attribute__((annotate(\"aclspv_storage_class(1)\"))) f3* in\n",
"    , __attribute__((annotate(\"aclspv_storage_class(3)\"))) f3* out\n",
") {\n",
"    *out = wg->m.c[1] + *in;\n",
"}\n",
};

/** compile `s_head + c_kernel` and return the compile result. */
static aclspv_compile_t s_build(
		const char* const*	c_kernel
		, unsigned		c_n
		, const char*		c_out
		) {
	struct CXUnsavedFile	files[2];
	const char*		ARG[] = {"main.c"};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	aclspv_compile_t	RET;
	acltest_spirv_stats	stats;
	char			src[2048];
	unsigned		i;

	src[0] = 0;

	acltestcfg();
	acltest_concat(src, s_head, (unsigned)(sizeof(s_head) / sizeof(s_head[0])));

	for(i = 0; i < c_n; ++i)
		strcat(src, c_kernel[i]);

	files[0].Contents	= src;
	files[0].Filename	= "main.c";
	files[0].Length		= (unsigned long)strlen(src);

	files[1].Contents	= s_oclbase;
	files[1].Filename	= "opencl-c-base.h";
	files[1].Length		= sizeof(s_oclbase) - 1;

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0 = ACLSPV_CTX_FLAG0_SYMBOL;

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[matrix-storage] init failed\n", stderr);
		return ACLSPV_COMPILE_PRM_INVAL_NIL;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, files, 2, ARG, 1, 0);

	if(!CTX.m_err)
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);

	if(RET || !spirv) {
		free(spirv);
		return RET ? RET : ACLSPV_COMPILE_PRM_INVAL_NIL;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[matrix-storage] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return ACLSPV_COMPILE_PRM_INVAL_NIL;
	}

	printf("%s: %u words\n", c_out ? c_out : "(no dump)", count);

	if(c_out) {
		FILE* const fp = fopen(c_out, "wb");

		if(fp) {
			fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
			fclose(fp);
		}
	}

	free(spirv);
	return ACLSPV_COMPILE_OK;
}

int main(void) {
	aclspv_compile_t RET;

	RET = s_build(
			s_push
			, (unsigned)(sizeof(s_push) / sizeof(s_push[0]))
			, 0);

	printf("aclspv_compile push constant: %d\n", (int)RET);

	if(RET) {
		fputs("[matrix-storage] the push constant matrix is not read\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(
			s_work
			, (unsigned)(sizeof(s_work) / sizeof(s_work[0]))
			, ACLTEST_OUT);

	printf("aclspv_compile workgroup: %d\n", (int)RET);

	if(RET) {
		fputs("[matrix-storage] the workgroup matrix is not read\n", stderr);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
