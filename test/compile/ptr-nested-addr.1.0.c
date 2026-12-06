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

/** the ADDRESS of a subscript of a subscript: `p = &a[i][j]`.
 *
 * the address-of marks its operand slot with ADDR_OF_ELM, and that flag makes
 * EVERY level of a nested subscript hand back an ADDRESS instead of a value.
 * the operand's own carve then writes its extra over that same slot — so the
 * flag has to be carried across that write, exactly like the purity bits
 * beside it. without it the outer level typed its element one step short
 * (`ptr -> int[3]` for an `int*`), which the assignment then refused.
 *
 * the base a level layers on is the view the level BELOW named: for `a[i][j]`
 * that is the view of `a[i]`, and for a run-time index it is the same, since
 * the index is an instruction of its own by then.
 * */
/** the same over a MEMBER's array: the element's address names the member's
 * storage class, and spir-v re-types no pointer — a `StorageBuffer` pointer
 * cannot be held in a Function variable. refused, and named. */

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

/** compile `c_lines`, reporting the code and, when it produced a module, the
 * number of `OpAccessChain`s in it. */
static aclspv_compile_t s_build(
		const char* c_path,
		const char* const	c_out,
		unsigned* ae2f_restrict	r_chain
		) {
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_compile_t	RET;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	const char*		ARG[3];

	ARG[0] = c_path;
	ARG[1] = "-I";
	ARG[2] = __ACLSPV_RSC_DIR "/inc";

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0		= ACLSPV_CTX_FLAG0_SYMBOL
		| ACLSPV_CTX_FLAG0_KILL_ON_DIAGNOSTICS;
	usrcfg.m_mdl_mem	= SpvMemoryModelVulkan;
	usrcfg.m_ver_spv	= aclspv_ver_spv(1, 6);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[ptr-nested-addr] init failed\n", stderr);
		return ACLSPV_COMPILE_PRM_INVAL_NIL;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, 0, 0, ARG, 3, 0);

	if(!CTX.m_err) {
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);
	}

	RET = CTX.m_err;
	*r_chain = 0;

	if(!RET && spirv) {
		*r_chain = s_count_op(spirv, count, (unsigned)SpvOpAccessChain);

		if(c_out) {
			FILE* const fp = fopen(c_out, "wb");

			if(!fp) {
				fprintf(stderr, "[ptr-nested-addr] cannot write %s\n", c_out);
				free(spirv);
				aclspv_fini_ctx(&CTX);
				return ACLSPV_COMPILE_INSUFFICIENT_BUFFER_LENGTH;
			}

			fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
			fclose(fp);
		}
	}

	free(spirv);
	aclspv_fini_ctx(&CTX);

	return RET;
}

int main(void) {
	unsigned		chain = 0;
	aclspv_compile_t	RET;

	RET = s_build(__ACLSPV_RSC_DIR "/test/compile/ptr-nested-addr.c"
			, ACLTEST_OUT, &chain);
	printf("aclspv_compile: %d\n", (int)RET);
	printf("access chain: %u\n", chain);

	if(RET != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[ptr-nested-addr] compile failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	/** every address is one `OpAccessChain` per level: 2 + 2 + 2 + 3, plus
	 * the ones the reads and the stores make. */
	if(chain < 9) {
		fputs("[ptr-nested-addr] the chains are missing\n", stderr);
		return EXIT_FAILURE;
	}

	/** a member's array: the pointer's STORAGE CLASS cannot change. */
	chain = 0;
	RET = s_build(__ACLSPV_RSC_DIR "/test/compile/ptr-nested-member.c"
			, 0, &chain);
	printf("aclspv_compile member: %d\n", (int)RET);

	if(!RET) {
		fputs("[ptr-nested-addr] a buffer pointer was stored in a Function "
				"variable\n", stderr);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
