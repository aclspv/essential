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

#include <acltest/srcdir.h>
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

/** compile `s_head + c_kernel` and return the compile result. */
static aclspv_compile_t s_build(
		const char* c_path
		, const char* c_out
		) {
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	const char*		ARG[3];
	aclspv_compile_t	RET;
	acltest_spirv_stats	stats;

	ARG[0] = c_path;
	ARG[1] = "-I";
	ARG[2] = __ACLSPV_RSC_DIR "/inc";

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0 = ACLSPV_CTX_FLAG0_SYMBOL;

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[matrix-storage] init failed\n", stderr);
		return ACLSPV_COMPILE_PRM_INVAL_NIL;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, 0, 0, ARG, 3, 0);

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
			__ACLSPV_RSC_DIR "/test/compile/matrix-storage-push.c"
			, 0);

	printf("aclspv_compile push constant: %d\n", (int)RET);

	if(RET) {
		fputs("[matrix-storage] the push constant matrix is not read\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(
			__ACLSPV_RSC_DIR "/test/compile/matrix-storage-work.c"
			, ACLTEST_OUT);

	printf("aclspv_compile workgroup: %d\n", (int)RET);

	if(RET) {
		fputs("[matrix-storage] the workgroup matrix is not read\n", stderr);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
