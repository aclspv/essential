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

/** the rules `OpCooperativeMatrixReduceEXT` puts on its participants:
 *
 *   - the mask is a row, a column, or a 2x2, or `row | column`; 2x2 stands alone
 *   - the shape follows the mask: 2x2 halves both sides, a row reduction keeps
 *     the rows, a column one keeps the columns
 *   - both types are accumulators
 *   - the combiner takes exactly two components and returns one
 * */

#define	S_BODY(c_decl, c_body)					\
	c_decl							\
	"    r = " c_body ";\\n"					\
	"    *out = 1.0f;\\n"					\
	"    r = r;\\n"						\
	"}\\n"

/** a row reduction keeps the ROWS: a 3-row result over a 4-row matrix has no
 * meaning. the declared return type is what the carve checks. */

/** compile `s_head + c_kernel`; the declaration sits before the body so the
 * frontend has nothing to complain about. */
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
	/** the frontend catches a mismatched ARGUMENT (a combiner of the wrong
	 * shape, a non-accumulator where one is declared); the compiler catches a
	 * mismatched DECLARATION (the mask, the resulting shape). both are asked. */
	usrcfg.m_flag0		= ACLSPV_CTX_FLAG0_SYMBOL
		| (c_kill ? ACLSPV_CTX_FLAG0_KILL_ON_DIAGNOSTICS : (aclspv_flag32_t)0);
	usrcfg.m_mdl_mem	= SpvMemoryModelVulkan;
	usrcfg.m_ver_spv	= aclspv_ver_spv(1, 6);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[matrix-coop-reduce-fail] init failed\n", stderr);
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

	RET = s_build(__ACLSPV_RSC_DIR "/test/mat-fail/matrix-coop-reduce-mode.c", 0);
	printf("aclspv_compile mode: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-reduce-fail] 2x2 was combined with another mode\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(__ACLSPV_RSC_DIR "/test/mat-fail/matrix-coop-reduce-shape.c", 0);
	printf("aclspv_compile shape: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-reduce-fail] a row reduction changed the row count\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(__ACLSPV_RSC_DIR "/test/mat-fail/matrix-coop-reduce-combine.c", 1);
	printf("aclspv_compile combiner: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-reduce-fail] a three-parameter combiner was accepted\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(__ACLSPV_RSC_DIR "/test/mat-fail/matrix-coop-reduce-use.c", 1);
	printf("aclspv_compile use: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-reduce-fail] a non-accumulator was reduced\n", stderr);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
