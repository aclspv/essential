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

/** untyped pointer access chain + atomic:
 *
 *   aclspv_untyped_access_chain(base, index)
 *
 * the base carries a single-member carrier type; the access chain records the
 * selected data type, and the atomic lane recovers the pointee from it.
 * */
static const char* const s_lines[] = {
"typedef unsigned int u32;\n",
"typedef int i32;\n",
"struct s_buf { u32 m[4]; }\n",
"    __attribute__((annotate(\"aclspv_untyped_ptr(12)\")));\n",
"struct s_buf aclspv_untyped_access_chain(struct s_buf, i32);\n",
"struct s_buf aclspv_untyped_inbounds_access_chain(struct s_buf, i32);\n",
"struct s_buf aclspv_untyped_ptr_access_chain(struct s_buf, i32, i32);\n",
"u32 aclspv_atom_add(struct s_buf, u32, u32, u32) __attribute__((overloadable));\n",
"struct s_buf get_buf(struct s_buf p) { return p; }\n",
"u32 t_chain(struct s_buf p) {\n",
"    struct s_buf r = get_buf(p);\n",
"    struct s_buf q = aclspv_untyped_access_chain(r, 0);\n",
"    struct s_buf s = aclspv_untyped_inbounds_access_chain(p, 1);\n",
"    struct s_buf t = aclspv_untyped_ptr_access_chain(p, 0, 2);\n",
"    return aclspv_atom_add(q, 2, 0x108, 1)\n",
"        + aclspv_atom_add(s, 2, 0x108, 1)\n",
"        + aclspv_atom_add(t, 2, 0x108, 1);\n",
"}\n",

};
static char s_src[4096];

static aclspv_bool_t s_vk_check(
		const char* ae2f_restrict c_name,
		ae2f_unused aclspv_bool_t c_require_enabled,
		ae2f_unused aclspv_usrcfg_vkext_client_t c_client
		) {
	(void)c_name;
	(void)c_require_enabled;
	(void)c_client;
	return 0;
}

static aclspv_bool_t s_vk_tryadd(
		const char* ae2f_restrict c_name,
		ae2f_unused aclspv_bool_t c_require_enabled,
		ae2f_unused aclspv_usrcfg_vkext_client_t c_client
		) {
	(void)c_name;
	(void)c_require_enabled;
	(void)c_client;
	return 0;
}

int main(void) {
	struct CXUnsavedFile	files[2];
	const char*		ARG[] = {"main.c"};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	acltest_spirv_stats	stats;
	aclspv_compile_t	RET;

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
	usrcfg.m_mdl_mem = SpvMemoryModelGLSL450;
	usrcfg.m_vk_ext_req_check = s_vk_check;
	usrcfg.m_vk_ext_req_tryadd = s_vk_tryadd;

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[untyped-ptr] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, files, 2, ARG, 1, 0);

	if(!CTX.m_err)
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);

	printf("aclspv_compile: %d\n", (int)RET);
	printf("output spirv: %p, %u\n", (void*)spirv, count);

	if(RET != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[untyped-ptr] compile failed: %d\n", (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!spirv || acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[untyped-ptr] invalid spir-v output\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		const unsigned c_ty = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpTypeUntypedPointerKHR);
		const unsigned c_chain = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpUntypedAccessChainKHR);
		const unsigned c_chain_in = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpUntypedInBoundsAccessChainKHR);
		const unsigned c_ptr = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpUntypedPtrAccessChainKHR);
		const unsigned c_atom = acltest_spirv_count_op(
				spirv, count, (unsigned)SpvOpAtomicIAdd);

		printf("untyped-ptr: ty=%u chain=%u inbounds=%u ptr=%u atom=%u\n",
				c_ty, c_chain, c_chain_in, c_ptr, c_atom);

		if(c_ty != 1 || c_chain != 1 || c_chain_in != 1
				|| c_ptr != 1 || c_atom != 3) {
			fputs("[untyped-ptr] the untyped chain/atomic is missing\n", stderr);
			free(spirv);
			return EXIT_FAILURE;
		}
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[untyped-ptr] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
