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

#include <acltest/onefile.h>

/** POINTER ARITHMETIC, under the model that defines it.
 *
 * a logical pointer is an abstract handle: no size, no order, no step — every
 * form below is refused there with `ACLSPV_COMPILE_POINTER_ARITHMETIC`. a
 * PHYSICAL one is an address: `p + n`, `p - n`, `p - q`, `p += n`, `++p` and a
 * COMPARISON all have instructions, and `*(q + 1)` reaches the pointer the
 * expression produced.
 *
 * also here: `p[0].c[i]` — a member of a SUBSCRIPTED element, read and
 * written — works in BOTH models, because `p[0]` is a no-op step and the
 * member is selected on the element the view names.
 * */
static const char* const s_head[] = {
"typedef int i32;\n",
};

/** every pointer form, under a physical model. */
static const char* const K_PHYS[] = {
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
"void t(__attribute__((annotate(\"aclspv_storage_class(12)\"))) i32* io) {\n",
"    i32 a[4];\n",
"    i32* q;\n",
"    i32* r;\n",
"    int i;\n",
"    i = io[0];\n",
"    a[0] = 1; a[1] = 2; a[2] = 3;\n",
"    q = &a[0];\n",
"    io[1] = *(q + 1);\n",
"    io[2] = *(1 + q);\n",
"    io[3] = *(q + i);\n",
"    io[4] = *(q + 2 - 1);\n",
"    q += 1;\n",
"    io[5] = q[0];\n",
"    q -= 1;\n",
"    ++q;\n",
"    --q;\n",
"    r = &a[2];\n",
"    io[6] = r - q;\n",
"    io[7] = (q == r);\n",
"    io[8] = (q != r);\n",
"    io[9] = (q < r);\n",
"    io[10] = (q >= r);\n",
"    io[11] = (q != 0);\n",
"    io[12] = (q == 0);\n",
"    io[13] = (0 != q);\n",
"}\n",
};

/** the deref of an ADDRESS, and a member through a pointer EXPRESSION: both
 * operand shapes name no readable pointer register, so the value the
 * expression produced is what the ghost roots on. */
static const char* const K_VALUE[] = {
"typedef struct { i32 x; i32 y; } st;\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
"void t(__attribute__((annotate(\"aclspv_storage_class(12)\"))) i32* io) {\n",
"    i32 a[4];\n",
"    st s[2];\n",
"    st* p;\n",
"    a[0] = 1; a[1] = 2;\n",
"    s[0].x = 1; s[1].x = 2; s[1].y = 3;\n",
"    p = &s[0];\n",
"    io[0] = *(&a[1]);\n",
"    io[1] = (p + 1)->x;\n",
"    io[2] = (*(p + 1)).y;\n",
"    (p + 1)->x = 9;\n",
"    io[3] = s[1].x;\n",
"}\n",
};

/** `p[0].c[i]`: a member of the element the pointer names. */
static const char* const K_MEMBER[] = {
"typedef struct { i32 c[4]; } v4;\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
"void t(\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) v4* p,\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) i32* io\n",
") {\n",
"    int i;\n",
"    i = io[0];\n",
"    io[1] = p[0].c[i];\n",
"    p[0].c[i] = 5;\n",
"    io[2] = p[0].c[1];\n",
"}\n",
};
static char s_src[4096];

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
		const char* const*		c_kernel,
		const unsigned			c_n,
		const char* const		c_out,
		unsigned* ae2f_restrict	r_step
		) {
	struct CXUnsavedFile	files[2];
	const char*		ARG[] = {"main.c"};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_compile_t	RET;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	unsigned		i;

	acltestcfg();
	acltest_concat(s_src, s_head, (unsigned)(sizeof(s_head) / sizeof(s_head[0])));

	for(i = 0; i < c_n; ++i)
		strcat(s_src, c_kernel[i]);

	files[0].Contents	= s_src;
	files[0].Filename	= "main.c";
	files[0].Length		= (unsigned long)strlen(s_src);

	files[1].Contents	= s_oclbase;
	files[1].Filename	= "opencl-c-base.h";
	files[1].Length		= sizeof(s_oclbase) - 1;

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0		= ACLSPV_CTX_FLAG0_SYMBOL
		| ACLSPV_CTX_FLAG0_KILL_ON_DIAGNOSTICS;
	usrcfg.m_mdl_mem	= SpvMemoryModelVulkan;
	usrcfg.m_mdl_addr	= c_mdl_addr;
	usrcfg.m_ver_spv	= aclspv_ver_spv(1, 6);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[ptr-arith] init failed\n", stderr);
		return ACLSPV_COMPILE_CXTP_ZERO;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, files, 2, ARG, 1, 0);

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

	/** PHYSICAL: every form has an instruction. */
	RET = s_build((aclspv_wrd_t)SpvAddressingModelPhysical64, K_PHYS
			, (unsigned)(sizeof(K_PHYS) / sizeof(K_PHYS[0]))
			, ACLTEST_OUT, &step);
	printf("aclspv_compile physical: %d\n", (int)RET);
	printf("pointer steps: %u\n", step);

	if(RET != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[ptr-arith] physical compile failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	if(!step) {
		fputs("[ptr-arith] no pointer step was emitted\n", stderr);
		return EXIT_FAILURE;
	}

	/** the deref of an address, and a member through a pointer expression. */
	step = 0;
	RET = s_build((aclspv_wrd_t)SpvAddressingModelPhysical64, K_VALUE
			, (unsigned)(sizeof(K_VALUE) / sizeof(K_VALUE[0])), 0, &step);
	printf("aclspv_compile value: %d\n", (int)RET);

	if(RET != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[ptr-arith] *(address) or a member through a pointer "
				"expression failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	/** LOGICAL: not one of them. */
	step = 0;
	RET = s_build((aclspv_wrd_t)SpvAddressingModelLogical, K_PHYS
			, (unsigned)(sizeof(K_PHYS) / sizeof(K_PHYS[0])), 0, &step);
	printf("aclspv_compile logical: %d\n", (int)RET);

	if(RET != ACLSPV_COMPILE_POINTER_ARITHMETIC) {
		fprintf(stderr, "[ptr-arith] a logical pointer stepped: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	/** the member of a subscripted element works in EITHER model. */
	step = 0;
	RET = s_build((aclspv_wrd_t)SpvAddressingModelLogical, K_MEMBER
			, (unsigned)(sizeof(K_MEMBER) / sizeof(K_MEMBER[0])), 0, &step);
	printf("aclspv_compile member: %d\n", (int)RET);

	if(RET != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[ptr-arith] p[0].c[i] failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
