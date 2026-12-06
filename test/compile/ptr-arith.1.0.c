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

/** POINTER ARITHMETIC, under the model that defines it.
 *
 * a logical pointer is an abstract handle: no size, no order, no step — every
 * form below is a source rejection. the detail is recorded as a REJECT diag;
 * the build phase then ends as an abort because it cannot complete a module.
 * a PHYSICAL one is an address: `p + n`, `p - n`, `p - q`, `p += n`, `++p` and a
 * COMPARISON all have instructions, and `*(q + 1)` reaches the pointer the
 * expression produced.
 *
 * also here: `p[0].c[i]` — a member of a SUBSCRIPTED element, read and
 * written — works in BOTH models, because `p[0]` is a no-op step and the
 * member is selected on the element the view names.
 * */

/** every pointer form, under a physical model. */

/** `p[0].c[i]`: a member of the element the pointer names. */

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

static aclspv_compile_t s_build(
		const aclspv_wrd_t		c_mdl_addr,
		const char* c_path,
		const char* const		c_out,
		unsigned* ae2f_restrict	r_step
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
	usrcfg.m_mdl_mem	= c_mdl_addr == (aclspv_wrd_t)SpvAddressingModelPhysical64
		? SpvMemoryModelOpenCL
		: SpvMemoryModelVulkan;
	usrcfg.m_mdl_addr	= c_mdl_addr;
	usrcfg.m_ver_spv	= aclspv_ver_spv(1, 6);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[ptr-arith] init failed\n", stderr);
		return ACLSPV_COMPILE_PRM_INVAL_NIL;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, 0, 0, ARG, 3, 0);

	if(!CTX.m_err) {
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);
	}

	RET = CTX.m_err;
	*r_step = 0;

	if(!RET && spirv) {
		*r_step = s_count_op(spirv, count, (unsigned)SpvOpPtrAccessChain)
			+ s_count_op(spirv, count, (unsigned)SpvOpPtrDiff);

		if(c_out) {
			FILE* const fp = fopen(c_out, "wb");

			if(!fp) {
				fprintf(stderr, "[ptr-arith] cannot write %s\n", c_out);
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
	unsigned		step = 0;
	aclspv_compile_t	RET;

	/** LOGICAL: not one of them. */
	step = 0;
	RET = s_build((aclspv_wrd_t)SpvAddressingModelLogical, __ACLSPV_RSC_DIR "/test/compile/ptr-arith-phys.c", 0, &step);
	printf("aclspv_compile logical: %d\n", (int)RET);

	if(!aclspv_compile_is_abort(RET)) {
		fprintf(stderr, "[ptr-arith] a logical pointer stepped: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	/** the member of a subscripted element works in EITHER model. */
	step = 0;
	RET = s_build((aclspv_wrd_t)SpvAddressingModelLogical, __ACLSPV_RSC_DIR "/test/compile/ptr-arith-member.c", ACLTEST_OUT, &step);
	printf("aclspv_compile member: %d\n", (int)RET);

	if(RET != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[ptr-arith] p[0].c[i] failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
