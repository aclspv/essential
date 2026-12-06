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
#include <acltest/compile.h>
#include <acltest/spirv.h>

/**
 * a pointer argument binds to an inlined callee.
 *
 * a plain `i32*` parameter is a pointer to Function storage (aclty's default
 * for an unannotated pointer, see by_cursor/common.c), and the address of a
 * local is a pointer to Function storage too, so the two match and the call
 * can be carved into the caller.
 *
 * the argument that reaches the inliner must be the typed pointer VALUE: the
 * call path unwraps the address's OpCopyObject so an OpFunctionCall names the
 * memory object, and handing that unwrapped id to the inliner gave it a
 * storage id whose type is the pointee. the callee's own `*p` then failed to
 * carve (`ACLSPV_COMPILE_UNHANDLED`) for a body that had nothing wrong
 * with it.
 * */

int main(void) {
	const char* ARG[] = {__ACLSPV_RSC_DIR "/test/compile/inline-ptr-arg.1.0.c"};
	aclspv_compile_t RET;
	aclspv_wrd_t* spirv = 0;
	aclspv_wrdcount_t count = 0;
	unsigned calls, vars;
	acltest_spirv_stats stats;

	RET = dbg_aclspv_compile_src(ARG[0], &count, &spirv, 0, 0);

	printf("aclspv_compile: %d\n", (int)RET);
	printf("output spirv: %p, %u\n", (void*)spirv, count);

	if(RET != ACLSPV_COMPILE_OK || !spirv) {
		fprintf(stderr, "[inline-ptr-arg] compile failed: %d\n", (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats)) {
		fputs("[inline-ptr-arg] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	calls = acltest_spirv_count_op(spirv, count,
			(unsigned)ACLTEST_SPV_OP_FUNCTION_CALL);
	vars = acltest_spirv_count_var_in(spirv, count,
			(aclspv_wrd_t)SpvStorageClassFunction);

	printf("calls=%u fn_vars=%u\n", calls, vars);

	/** both always_inline bodies are carved into the entry; the local `t`
	 * keeps its Function-storage OpVariable because its address escapes. */
	if(calls || !vars) {
		fputs("[inline-ptr-arg] the pointer-taking callees were not inlined\n",
				stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!stats.m_targets_ok) {
		fputs("[inline-ptr-arg] a branch target names no label\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[inline-ptr-arg] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
