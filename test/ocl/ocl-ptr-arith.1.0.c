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
#include <acltest/spirv.h>

/** OpenCL physical addressing, and its integer type canonicalisation.
 *
 * OpenCL modules carry Kernel capability, and a Kernel module forbids signed
 * OpTypeInt. the signed and unsigned names therefore share ONE
 * OpTypeInt 32 0 declaration; the instruction still chooses OpSDiv / OpUDiv
 * from the C signedness. the function types are shared the same way: two
 * signatures that differ only in signedness emit one OpTypeFunction.
 *
 * pointer arithmetic is the Physical64 spelling, over a CrossWorkgroup
 * pointer. the module has no entry point: this test is about the type and
 * instruction shape, not the Kernel entry-point lowering.
 * */
static const char* const s_lines[] = {
"typedef unsigned int u32;\n",
"typedef int i32;\n",
"#define AC(a) __attribute__((annotate(a)))\n",
"struct S { u32 a; i32 b; };\n",
"i32 divs(i32 a, i32 b) { return a / b; }\n",
"u32 divu(u32 a, u32 b) { return a / b; }\n",
"u32 second(AC(\"aclspv_storage_class(5)\") u32 *p, u32 i) { return p[i]; }\n",
"u32 local(u32 x) {\n",
"    u32 a[2];\n",
"    u32 *q;\n",
"    a[0] = x;\n",
"    q = &a[0];\n",
"    return q[1u] + a[0];\n",
"}\n",
"u32 st(struct S s) { return s.a + (u32)s.b; }\n",
};
static char s_src[4096];

static unsigned s_count_op(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		unsigned		c_op
		) {
	aclspv_wrdcount_t i = 5;
	unsigned n = 0;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return n;

		if((unsigned)(rd[i] & 0xffff) == c_op)
			++n;

		i += wc;
	}

	return n;
}

/** count OpTypeInt 32 1: a Kernel module must carry none. */
static unsigned s_count_signed_int(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c
		) {
	aclspv_wrdcount_t i = 5;
	unsigned n = 0;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return n;

		if((unsigned)(rd[i] & 0xffff) == (unsigned)SpvOpTypeInt
				&& wc == 4 && rd[i + 3] == 1)
			++n;

		i += wc;
	}

	return n;
}

int main(void) {
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	struct CXUnsavedFile	files[1];
	const char*		ARG[] = {"main.c"};
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	aclspv_compile_t	RET;
	acltest_spirv_stats	stats;

	acltestcfg();
	acltest_concat(s_src, s_lines, (unsigned)(sizeof(s_lines) / sizeof(s_lines[0])));

	files[0].Contents	= s_src;
	files[0].Filename	= "main.c";
	files[0].Length		= (unsigned long)strlen(s_src);

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0		= ACLSPV_CTX_FLAG0_SYMBOL;
	usrcfg.m_mdl_mem	= SpvMemoryModelOpenCL;
	usrcfg.m_mdl_addr	= SpvAddressingModelPhysical64;
	usrcfg.m_ver_spv	= aclspv_ver_spv(1, 0);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[ocl-ptr-arith] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, files, 1, ARG, 1, 0);

	if(!CTX.m_err)
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);

	printf("aclspv_compile: %d\n", (int)RET);
	printf("output spirv: %p, %u\n", (void*)spirv, count);

	if(RET != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[ocl-ptr-arith] compile failed: %d\n", (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!spirv) {
		fputs("[ocl-ptr-arith] compile produced no spir-v\n", stderr);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[ocl-ptr-arith] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		const unsigned c_int = s_count_op(
				spirv, count, (unsigned)SpvOpTypeInt);
		const unsigned c_signed = s_count_signed_int(spirv, count);
		const unsigned c_sdiv = s_count_op(
				spirv, count, (unsigned)SpvOpSDiv);
		const unsigned c_udiv = s_count_op(
				spirv, count, (unsigned)SpvOpUDiv);
		const unsigned c_step = s_count_op(
				spirv, count, (unsigned)SpvOpPtrAccessChain);

		printf("typeint=%u signed=%u sdiv=%u udiv=%u step=%u\n"
				, c_int, c_signed, c_sdiv, c_udiv, c_step);

		if(c_signed) {
			fputs("[ocl-ptr-arith] a Kernel module carries a signed OpTypeInt\n"
					, stderr);
			free(spirv);
			return EXIT_FAILURE;
		}

		if(c_int != 1) {
			fputs("[ocl-ptr-arith] OpTypeInt is not canonicalised to one width\n"
					, stderr);
			free(spirv);
			return EXIT_FAILURE;
		}

		if(!c_sdiv || !c_udiv) {
			fputs("[ocl-ptr-arith] signedness was lost in instruction selection\n"
					, stderr);
			free(spirv);
			return EXIT_FAILURE;
		}

		if(!c_step) {
			fputs("[ocl-ptr-arith] the pointer step is missing\n", stderr);
			free(spirv);
			return EXIT_FAILURE;
		}
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[ocl-ptr-arith] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
