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

/**
 * a member's base alignment in STD140 is a property of the LAYOUT, not of the
 * type.
 *
 *  - a `vec2` is an 8-byte slot. only a structure, an array and a matrix are
 *    rounded up to the base alignment of a vec4.
 *  - the member type itself is SHARED: the `vec2` behind the std140 block is
 *    the same node the std430 block uses. a std140 pass must not change its
 *    alignment, or the std430 block built after it would move the member to
 *    16.
 *
 * the two blocks below differ in shape so they cannot be interned into one,
 * while the `f32x2` behind both is the SAME type node: the first block is
 * std140 and the second std430. `b` is at offset 8 in both, and there must be
 * no 16-byte offset at all (with the old "bump the type" rule both blocks put
 * the std430 member at 16 after the std140 block had touched the vector).
 * */
static const char* const s_lines[] = {
"typedef float f32;\n",
"typedef float f32x2 __attribute__((ext_vector_type(2)));\n",
"typedef struct { f32 a; f32x2 b; } block140_t;\n",
"typedef struct { f32 x; f32 a; f32x2 b; } block430_t;\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
"void t(\n",
"    __attribute__((annotate(\"aclspv_layout(1)\")))\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) block140_t* u140,\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) block430_t* u430,\n",
"    __attribute__((annotate(\"aclspv_storage_class(3)\"))) f32x2* o\n",
") {\n",
"    *o = u140->b + u430->b;\n",
"}\n",
};
static char s_src[1024];

/** `OpMemberDecorate <id> <member> Offset <c_off>` count. */
static unsigned s_count_offset(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		unsigned		c_off
		) {
	aclspv_wrdcount_t	i = 5;
	unsigned		n = 0;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);
		const unsigned op = (unsigned)(rd[i] & 0xFFFFu);

		if(!wc || i + wc > c)
			break;

		if(op == (unsigned)SpvOpMemberDecorate
				&& wc >= 5
				&& (unsigned)rd[i + 3] == (unsigned)SpvDecorationOffset
				&& (unsigned)rd[i + 4] == c_off)
			++n;

		i += wc;
	}

	return n;
}

int main(void) {
	struct CXUnsavedFile	files[2];
	const char*		ARG[] = {"main.c"};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	acltest_spirv_stats	stats;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	aclspv_compile_t	RET;
	unsigned		off8;
	unsigned		off16;

	acltestcfg();
	acltest_concat(s_src, s_lines, (unsigned)(sizeof(s_lines) / sizeof(s_lines[0])));

	files[0].Contents	= s_src;
	files[0].Filename	= "main.c";
	files[0].Length		= (unsigned long)strlen(s_src);

	files[1].Contents	= s_oclbase;
	files[1].Filename	= "opencl-c-base.h";
	files[1].Length		= sizeof(s_oclbase) - 1;

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0		= ACLSPV_CTX_FLAG0_SYMBOL;

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[std140-align] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, files, 2, ARG, 1, 0);

	if(!CTX.m_err) {
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);
	}

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);

	printf("aclspv_compile: %d\n", (int)RET);
	printf("output spirv: %p, %u\n", (void*)spirv, count);

	if(RET != ACLSPV_COMPILE_OK || !spirv) {
		fprintf(stderr, "[std140-align] compile failed: %d\n", (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[std140-align] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	off8	= s_count_offset(spirv, count, 8);
	off16	= s_count_offset(spirv, count, 16);

	printf("member offset 8: %u, offset 16: %u\n", off8, off16);

	/** the std140 block and the std430 block both put `b` at 8. */
	if(off8 != 2) {
		fprintf(stderr, "[std140-align] expected two members at offset 8, got %u\n", off8);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(off16) {
		fprintf(stderr, "[std140-align] a vec2 member is at offset 16 (%u)\n", off16);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[std140-align] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
