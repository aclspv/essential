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

/** a cooperative matrix converts between major orders freely.
 *
 * the major order never reaches the type: `OpTypeCooperativeMatrixKHR` has no
 * layout operand, and the load and store carry theirs as an instruction
 * operand. so two cooperative matrices of one shape — one declared row-major,
 * the other column-major — are the SAME type, and `aclspv_matcvrt` between them
 * is an identity that emits no instruction.
 * */

/** the number of instructions with opcode `c_op`. */
static unsigned s_count_op(const aclspv_wrd_t* rd, aclspv_wrdcount_t c, unsigned c_op) {
	aclspv_wrdcount_t	i = 5;
	unsigned		n = 0;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);
		const unsigned op = (unsigned)(rd[i] & 0xffff);

		if(!wc || i + wc > c)
			return n;

		if(op == c_op)
			++n;

		i += wc;
	}

	return n;
}

int main(void);

/** 1 when the module declares `c_name` with `OpExtension`.
 *
 * the name is packed four characters to a word, NUL padded — the same shape
 * the emitter writes. */
static aclspv_bool_t s_has_ext(
		const aclspv_wrd_t*	rd
		, aclspv_wrdcount_t	c
		, const char*		c_name
		) {
	aclspv_wrdcount_t	i = 5;
	const unsigned		LEN = (unsigned)strlen(c_name);
	const unsigned		NW = (LEN + 4) / 4;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);
		const unsigned op = (unsigned)(rd[i] & 0xffff);

		if(!wc || i + wc > c)
			return 0;

		if(op == (unsigned)SpvOpExtension && wc == NW + 1) {
			unsigned k;
			unsigned ok = 1;

			for(k = 0; k < NW && ok; ++k) {
				const aclspv_wrd_t W = rd[i + 1 + k];
				unsigned b;

				for(b = 0; b < 4; ++b) {
					const unsigned IDX = k * 4 + b;
					const unsigned char WANT
						= IDX < LEN ? (unsigned char)c_name[IDX] : 0;
					const unsigned char GOT
						= (unsigned char)((W >> (b * 8)) & 0xff);

					if(GOT != WANT) {
						ok = 0;
						break;
					}
				}
			}

			if(ok)
				return 1;
		}

		i += wc;
	}

	return 0;
}

/** 1 when the module declares `c_cap` with `OpCapability`. */
static aclspv_bool_t s_has_cap(
		const aclspv_wrd_t*	rd
		, aclspv_wrdcount_t	c
		, unsigned		c_cap
		) {
	aclspv_wrdcount_t	i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);
		const unsigned op = (unsigned)(rd[i] & 0xffff);

		if(!wc || i + wc > c)
			return 0;

		if(op == (unsigned)SpvOpCapability && wc >= 2
				&& (unsigned)rd[i + 1] == c_cap)
			return 1;

		i += wc;
	}

	return 0;
}

int main(void) {
	const char*		ARG[] = {__ACLSPV_RSC_DIR "/test/mat/matrix-coop-cvrt.1.0.c", ACLTEST_DEV_INC, ACLTEST_BUILD_INC};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	acltest_spirv_stats	stats;

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0		= ACLSPV_CTX_FLAG0_SYMBOL;
	usrcfg.m_mdl_mem	= SpvMemoryModelVulkan;
	usrcfg.m_ver_spv	= aclspv_ver_spv(1, 6);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[matrix-coop-cvrt] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, 0, 0, ARG, 5, 0);

	if(!CTX.m_err) {
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);
	}

	aclspv_fini_ctx(&CTX);

	printf("aclspv_compile: %d\n", (int)CTX.m_err);
	printf("output spirv: %p, %u\n", (void*)spirv, count);

	if(CTX.m_err != ACLSPV_COMPILE_OK || !spirv) {
		fprintf(stderr, "[matrix-coop-cvrt] compile failed: %d\n", (int)CTX.m_err);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[matrix-coop-cvrt] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	/** one type for both major orders. */
	if(s_count_op(spirv, count, (unsigned)SpvOpTypeCooperativeMatrixKHR) != 1) {
		fputs("[matrix-coop-cvrt] the two major orders did not share one type\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	/** the conversion re-types: no matrix is copied or rebuilt. */
	if(s_count_op(spirv, count, (unsigned)SpvOpCompositeInsert)
			|| s_count_op(spirv, count, (unsigned)SpvOpCompositeExtract)
			|| s_count_op(spirv, count, (unsigned)SpvOpCopyObject)) {
		fputs("[matrix-coop-cvrt] the conversion emitted instructions of its own\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	/** a re-type between two spellings of ONE type is not a conversion: the
	 * relaxed clause does not apply, so neither does its extension. */
	if(s_has_ext(spirv, count, "SPV_EXT_cooperative_matrix_maintenance1")) {
		fputs("[matrix-coop-cvrt] a re-type declared the conversion extension\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(s_has_cap(spirv, count, (unsigned)SpvCapabilityCooperativeMatrixConversionsEXT)) {
		fputs("[matrix-coop-cvrt] a re-type declared the conversion capability\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[matrix-coop-cvrt] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
