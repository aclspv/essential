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

/** the rules `SPV_EXT_cooperative_matrix_maintenance1` puts on a conversion
 * between two cooperative matrices:
 *
 *   - the SCOPE matches
 *   - the USE direction is accumulator <-> A | B
 *   - the component converts within its kind (Op[F,S,U]Convert)
 *   - without the transpose the shapes are equal, with it they mirror
 *   - a transposing conversion takes an accumulator and produces A or B
 *   - a signedness change alone is `OpBitcast`, which the extension does NOT
 *     relax: the use has to stay put and no transpose rides along
 * */

#define	S_TAIL(c_decl, c_body)						\
	c_decl								\
	"    " c_body ";\\n"						\
	"    *out = 1.0f;\\n"						\
	"}\\n"

/** both are accumulators: the direction the extension allows is
 * accumulator <-> A | B, so two accumulators cannot convert. */

/** the direction allows A | B -> accumulator, but a TRANSPOSING conversion
 * must produce A | B and take an accumulator. */

/** `OpBitcast` renames the same bits: the USE has to stay exactly as it was,
 * so a signedness conversion cannot also move the tile from an accumulator to
 * A — that is what `Op[SU]Convert` does, and it changes the width too. */

/** a transpose rides on the instruction, and `OpBitcast` cannot be decorated
 * with one: the tile keeps its sides along with its use. */

static aclspv_compile_t s_build(const char* c_path) {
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
	usrcfg.m_flag0		= ACLSPV_CTX_FLAG0_SYMBOL;
	usrcfg.m_mdl_mem	= SpvMemoryModelVulkan;
	usrcfg.m_ver_spv	= aclspv_ver_spv(1, 6);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[matrix-coop-cvrt-fail] init failed\n", stderr);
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

	RET = s_build(__ACLSPV_RSC_DIR "/test/mat-fail/matrix-coop-cvrt-shape.c");
	printf("aclspv_compile shape: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-cvrt-fail] the shapes were allowed to differ\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(__ACLSPV_RSC_DIR "/test/mat-fail/matrix-coop-cvrt-use.c");
	printf("aclspv_compile use: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-cvrt-fail] an accumulator converted into an accumulator\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(__ACLSPV_RSC_DIR "/test/mat-fail/matrix-coop-cvrt-scope.c");
	printf("aclspv_compile scope: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-cvrt-fail] two scopes were mixed\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(__ACLSPV_RSC_DIR "/test/mat-fail/matrix-coop-cvrt-tr-use.c");
	printf("aclspv_compile transposing use: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-cvrt-fail] a transposing conversion produced an accumulator\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(__ACLSPV_RSC_DIR "/test/mat-fail/matrix-coop-cvrt-sign-use.c");
	printf("aclspv_compile signedness with a moving use: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-cvrt-fail] a signedness conversion moved the use, "
				"which OpBitcast cannot carry\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(__ACLSPV_RSC_DIR "/test/mat-fail/matrix-coop-cvrt-sign-tr.c");
	printf("aclspv_compile signedness with a transpose: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-cvrt-fail] a signedness conversion transposed, "
				"which OpBitcast cannot carry\n", stderr);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
