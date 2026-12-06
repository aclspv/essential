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

/** the shapes `OpCooperativeMatrixGetCoordinateEXT` and
 * `OpCooperativeMatrixLengthKHR` name are fixed by the specification:
 *
 *   - the coordinate's result is a vector of TWO 32-bit integers
 *   - its matrix is a cooperative matrix
 *   - its index is a 32-bit integer
 *   - the length's result is an UNSIGNED 32-bit integer
 *
 * a declaration that says otherwise would emit a module a validator rejects, so
 * it is refused here instead.
 * */

/** a declaration the compiler must refuse to honour, and a body that uses it. */
#define	S_CASE(c_decl, c_body)						\
	{								\
		c_decl							\
		"void t(\n"						\
		"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) f32* in,\n"	\
		"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) i32* out\n"	\
		") {\n"							\
		"    coop_acc m;\n"					\
		"    mat4 p;\n"						\
		"    f32x2 cf;\n"					\
		"    i32x2 ci;\n"					\
		"    i32 i;\n"						\
		"    m = m;\n"						\
		"    p = p;\n"						\
		"    i = i;\n"						\
		"    cf = cf;\n"					\
		"    ci = ci;\n"					\
		"    *in = 0.0f;\n"					\
		"    *out = 0;\n"					\
		c_body							\
	}

/** compile `s_head + c_kernel` (declarations come after the body) and report
 * the result. */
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
	/** a mismatched ARGUMENT is the frontend's catch, a mismatched
	 * DECLARATION is the compiler's: the flag decides which one is asked. */
	usrcfg.m_flag0		= ACLSPV_CTX_FLAG0_SYMBOL
		| (c_kill ? ACLSPV_CTX_FLAG0_KILL_ON_DIAGNOSTICS : (aclspv_flag32_t)0);
	usrcfg.m_mdl_mem	= SpvMemoryModelVulkan;
	usrcfg.m_ver_spv	= aclspv_ver_spv(1, 6);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[matrix-coop-coord-fail] init failed\n", stderr);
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

	RET = s_build(__ACLSPV_RSC_DIR "/test/mat-fail/matrix-coop-coord-res.c", 0);
	printf("aclspv_compile result type: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-coord-fail] a float result was accepted\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(__ACLSPV_RSC_DIR "/test/mat-fail/matrix-coop-coord-mat.c", 1);
	printf("aclspv_compile matrix operand: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-coord-fail] an ordinary matrix was accepted\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(__ACLSPV_RSC_DIR "/test/mat-fail/matrix-coop-coord-idx.c", 1);
	printf("aclspv_compile index type: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-coord-fail] a float index was accepted\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(__ACLSPV_RSC_DIR "/test/mat-fail/matrix-coop-coord-len.c", 0);
	printf("aclspv_compile length type: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-coord-fail] a signed length was accepted\n", stderr);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
