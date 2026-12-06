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


static aclspv_compile_t s_build(
		const char* c_path
		, const aclspv_bool_t	c_kill
		) {
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	const char*		ARG[3];
	aclspv_compile_t	RET;

	ARG[0] = c_path;
	ARG[1] = "-I";
	ARG[2] = __ACLSPV_RSC_DIR "/inc";

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0		= ACLSPV_CTX_FLAG0_SYMBOL
		| (c_kill
			? (aclspv_wrd_t)ACLSPV_CTX_FLAG0_KILL_ON_DIAGNOSTICS
			: (aclspv_wrd_t)0);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[incr-scalar] init failed\n", stderr);
		return ACLSPV_COMPILE_PRM_INVAL_NIL;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, 0, 0, ARG, 3, 0);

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
	RET = s_build(__ACLSPV_RSC_DIR "/test/mat-fail/incr-scalar-float.c", 0);
	printf("aclspv_compile float: %d\n", (int)RET);

	if(!RET) {
		fputs("[incr-scalar] a float was incremented\n", stderr);
		return EXIT_FAILURE;
	}

	/** a vector: c rejects `++v` itself, so the frontend is asked. */
	RET = s_build(__ACLSPV_RSC_DIR "/test/mat-fail/incr-scalar-vec.c", 1);
	printf("aclspv_compile vector: %d\n", (int)RET);

	if(!RET) {
		fputs("[incr-scalar] a vector was incremented\n", stderr);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
