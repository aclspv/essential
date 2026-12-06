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

/** indexing an ENTRY POINT's buffer argument.
 *
 * the argument is not its element: it names the interface BLOCK, whose member
 * is the runtime array the elements live in. `in[i]` is therefore TWO steps —
 * the block's member, then the element — and the member step carries index 0
 * of its own. the `p[0]`-is-`p` shortcut that drops it applies `i` to the
 * block's MEMBER list instead: `in[1]` asks a one-member struct for its second
 * member, which is a module a validator rejects.
 *
 * a plain FUNCTION parameter is the other shape: there `p` IS the element, so
 * `p[1]` is pointer arithmetic and stays refused (see the module written
 * here, and the restriction list in the language document).
 * */

/** the entry point's OWN arguments: the block descent is part of the chain,
 * so indexing them works — constant and runtime indices alike. */

/** a plain FUNCTION parameter: there `p` IS the element, so `p[1]` is
 * pointer arithmetic, and a LOGICAL pointer has no size to step by. */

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

/** compile `s_head + c_kernel`, writing the module to `c_out` when one is
 * named, and count the `OpAccessChain` steps in it. */
static aclspv_compile_t s_build(
		const char* c_path,
		const char* const		c_out,
		unsigned* ae2f_restrict	r_chain,
		aclspv_wrdcount_t* ae2f_restrict	r_count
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
		fputs("[ptr-block-index] init failed\n", stderr);
		return ACLSPV_COMPILE_PRM_INVAL_NIL;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, 0, 0, ARG, 3, 0);

	if(!CTX.m_err) {
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);
	}

	RET = CTX.m_err;
	*r_chain = 0;
	*r_count = 0;

	if(!RET && spirv) {
		*r_count = count;
		*r_chain = s_count_op(spirv, count, (unsigned)SpvOpAccessChain);

		if(c_out) {
			FILE* const fp = fopen(c_out, "wb");

			if(!fp) {
				fprintf(stderr, "[ptr-block-index] cannot write %s\n", c_out);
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
	aclspv_wrdcount_t	count = 0;
	unsigned		chain = 0;
	aclspv_compile_t	RET;

	/** a plain FUNCTION parameter: `p` IS the element, so `p[1]` is pointer
	 * arithmetic, which a LOGICAL pointer has no size for. */
	RET = s_build(__ACLSPV_RSC_DIR "/test/compile/ptr-block-plain.c"
			, 0, &chain, &count);
	printf("aclspv_compile plain pointer step: %d\n", (int)RET);

	if(!RET) {
		fputs("[ptr-block-index] a plain pointer parameter was stepped, which "
				"a logical pointer has no size for\n", stderr);
		return EXIT_FAILURE;
	}

	/** the entry point's own argument: the block descent is in the chain. */
	RET = s_build(__ACLSPV_RSC_DIR "/test/compile/ptr-block.c"
			, ACLTEST_OUT, &chain, &count);
	printf("aclspv_compile block index: %d\n", (int)RET);
	printf("output spirv: %u words\n", (unsigned)count);
	printf("access chain: %u\n", chain);

	if(RET != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[ptr-block-index] compile failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	/** three accesses, each a chain, and every one of them names the block's
	 * member before its element. */
	if(chain < 3) {
		fputs("[ptr-block-index] the element chains are missing\n", stderr);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
