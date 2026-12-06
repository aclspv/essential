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

/** `aclspv_matcvrt` only re-types a matrix.
 *
 * the call is an identity when the two c matrix types name one SPIR-V matrix
 * type. a pair that differs in the type — here 4 columns against 3 — would need
 * a real conversion, which the call does not define: it must be rejected
 * loudly rather than silently changing the shape of the value.
 *
 * the memory major order is NOT part of the type: it belongs to the
 * declaration that stores the matrix, so it does not enter this check.
 *
 * this is the negative counterpart of test/mat: it asserts the rejection, so
 * it writes no module.
 * */

/** concatenate one line table into `c_out`. */
static aclspv_compile_t s_compile(
		const char*			c_path,
		aclspv_wrdcount_t* ae2f_restrict	wr_count
		) {
	aclspv_wrd_t*		spirv = 0;
	aclspv_compile_t	RET;

	RET = dbg_aclspv_compile_src(c_path, wr_count, &spirv, 0, 0);

	free(spirv);

	return RET;
}

int main(void);

int main(void) {
	aclspv_wrdcount_t	count = 0;
	aclspv_compile_t	RET_OK;
	aclspv_compile_t	RET_BAD;

	/** the identity conversion compiles. */
	RET_OK = s_compile(
			__ACLSPV_RSC_DIR "/test/mat-fail/matrix-cvrt-ok.c"
			, &count);

	printf("identity compile: %d (%u words)\n", (int)RET_OK, (unsigned)count);

	if(!(RET_OK == ACLSPV_COMPILE_OK && count)) {
		fprintf(stderr, "[matrix-cvrt-fail] the identity conversion was rejected: %d\n"
				, (int)RET_OK);
		return EXIT_FAILURE;
	}

	/** a shape mismatch must be rejected loudly. */
	RET_BAD = s_compile(
			__ACLSPV_RSC_DIR "/test/mat-fail/matrix-cvrt-bad-shape.c"
			, &count);

	printf("shape mismatch compile: %d\n", (int)RET_BAD);

	if(RET_BAD == ACLSPV_COMPILE_OK) {
		fputs("[matrix-cvrt-fail] a matrix conversion across SPIR-V shapes was accepted\n", stderr);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
