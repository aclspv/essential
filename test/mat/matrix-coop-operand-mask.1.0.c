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

/** the optional operand of `OpCooperativeMatrixMulAddKHR` is the Cooperative
 * Matrix Operands mask, and it is a LITERAL word of the instruction — not an
 * id. `aclspv_mat_coop_fma(a, b, c)` leaves it out (the instruction is six
 * words: opcode, result type, result, A, B, C), and `aclspv_mat_coop_fma(a, b,
 * c, mask)` appends the mask as the seventh word.
 * */

int main(void) {
	const char*		ARG[] = {__ACLSPV_RSC_DIR "/test/mat/matrix-coop-operand-mask.1.0.c", ACLTEST_DEV_INC, ACLTEST_BUILD_INC};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	aclspv_compile_t	RET;
	acltest_spirv_stats	stats;
	aclspv_wrdcount_t	i = 5;
	unsigned		n_prod = 0;
	unsigned		n_mask = 0;

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0		= ACLSPV_CTX_FLAG0_SYMBOL;
	usrcfg.m_mdl_mem	= SpvMemoryModelVulkan;
	usrcfg.m_ver_spv	= aclspv_ver_spv(1, 6);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[matrix-coop-operand-mask] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, 0, 0, ARG, 5, 0);

	if(!CTX.m_err) {
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);
	}

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);

	printf("aclspv_compile: %d\n", (int)RET);
	printf("output spirv: %p, %u\n", (void*)spirv, count);

	if(RET != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[matrix-coop-operand-mask] compile failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	if(!spirv) {
		fputs("[matrix-coop-operand-mask] compile produced no spir-v\n", stderr);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[matrix-coop-operand-mask] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	/** walk the two products: the bare one is six words, the masked one is
	 * seven and its last word is the SaturatingAccumulationKHR bit. */
	while(i < count) {
		const unsigned wc = (unsigned)(spirv[i] >> 16);
		const unsigned op = (unsigned)(spirv[i] & 0xffff);

		if(!wc || i + wc > count)
			break;

		if(op == (unsigned)SpvOpCooperativeMatrixMulAddKHR) {
			++n_prod;

			if(wc == 6) {
				/* no mask: nothing after C */
			} else if(wc == 7) {
				if(spirv[i + 6] == 16u)
					++n_mask;
				else {
					fprintf(stderr, "[matrix-coop-operand-mask] the mask word is %u, want 16\n", (unsigned)spirv[i + 6]);
					free(spirv);
					return EXIT_FAILURE;
				}
			} else {
				fprintf(stderr, "[matrix-coop-operand-mask] unexpected product word count %u\n", (unsigned)wc);
				free(spirv);
				return EXIT_FAILURE;
			}
		}

		i += wc;
	}

	if(n_prod != 2u) {
		fputs("[matrix-coop-operand-mask] the two products are not in the module\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(n_mask != 1u) {
		fputs("[matrix-coop-operand-mask] no product carries SaturatingAccumulationKHR\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[matrix-coop-operand-mask] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
