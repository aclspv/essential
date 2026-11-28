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

/** the memory layout decorations of a matrix MEMBER.
 *
 * a matrix in a block is a member, so the layout rides on
 * `OpMemberDecorate`, not `OpDecorate`: the column stride is declared with
 * MatrixStride and the column-major default is the ABSENCE of RowMajor.
 *
 * a 3-component column is padded: `std140` and `std430` both align a `vec3` to
 * 16, so a 3x3 matrix strides by 16 and not by 12 — the host and the shader
 * have to agree on that number, which is why it is pinned here.
 * */
static const char* const s_lines[] = {
"typedef float f3 __attribute__((ext_vector_type(3)));\n",
"typedef float f4 __attribute__((ext_vector_type(4)));\n",
"typedef __attribute__((annotate(\"aclspv_colmgr\")))\n",
"    struct { f3 c[3]; } m3;\n",
"typedef __attribute__((annotate(\"aclspv_colmgr\")))\n",
"    struct { f4 c[4]; } m4;\n",
"struct block {\n",
"    m3 a;\n",
"    float pad;\n",
"    m4 b;\n",
"};\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
"void t(\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) struct block* p,\n",
"    __attribute__((annotate(\"aclspv_storage_class(3)\"))) f3* o3,\n",
"    __attribute__((annotate(\"aclspv_storage_class(3)\"))) f4* o4\n",
") {\n",
"    *o3 = p->a.c[0];\n",
"    *o4 = p->b.c[0];\n",
"}\n",
};
static char s_src[2048];

enum {
	S_DECOR_ROW_MAJOR	= 4,
	S_DECOR_MATRIX_STRIDE	= 7,
	S_OP_MEMBER_DECORATE	= 72
};

/** the number of `OpMemberDecorate` with decoration `c_dec`, and the widest
 * stride any of them carries. */
static unsigned s_member_decorate(
		const aclspv_wrd_t*	rd
		, aclspv_wrdcount_t	c
		, unsigned		c_dec
		, unsigned*		r_stride
		) {
	aclspv_wrdcount_t	i = 5;
	unsigned		n = 0;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);
		const unsigned op = (unsigned)(rd[i] & 0xffff);

		if(!wc || i + wc > c)
			return n;

		if(op == (unsigned)S_OP_MEMBER_DECORATE
				&& wc >= 4
				&& (unsigned)rd[i + 3] == c_dec) {
			++n;

			if(wc >= 5 && r_stride && (unsigned)rd[i + 4] > *r_stride)
				*r_stride = (unsigned)rd[i + 4];
		}

		i += wc;
	}

	return n;
}

int main(void) {
	struct CXUnsavedFile	files[2];
	const char*		ARG[] = {"main.c"};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	aclspv_compile_t	RET;
	acltest_spirv_stats	stats;
	unsigned		stride = 0;
	unsigned		n_stride;

	acltestcfg();
	acltest_concat(s_src, s_lines, (unsigned)(sizeof(s_lines) / sizeof(s_lines[0])));

	files[0].Contents	= s_src;
	files[0].Filename	= "main.c";
	files[0].Length		= (unsigned long)strlen(s_src);

	files[1].Contents	= s_oclbase;
	files[1].Filename	= "opencl-c-base.h";
	files[1].Length		= sizeof(s_oclbase) - 1;

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0 = ACLSPV_CTX_FLAG0_SYMBOL;

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[matrix-layout] init failed\n", stderr);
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

	if(RET != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[matrix-layout] compile failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	if(!spirv) {
		fputs("[matrix-layout] compile produced no spir-v\n", stderr);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[matrix-layout] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	/** both matrices — the 3x3 and the 4x4 — carry a stride. */
	n_stride = s_member_decorate(
			spirv, count, (unsigned)S_DECOR_MATRIX_STRIDE, &stride);

	printf("matrix stride decorations: %u, widest %u\n", n_stride, stride);

	if(n_stride < 2) {
		fputs("[matrix-layout] a matrix member has no MatrixStride\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	/** a vec3 column aligns to 16, so 3x3 strides by 16 and not by 12. */
	if(stride != 16) {
		fprintf(stderr, "[matrix-layout] the stride is %u, not 16\n", stride);
		free(spirv);
		return EXIT_FAILURE;
	}

	/** the default is column-major: RowMajor must NOT be there. */
	if(s_member_decorate(spirv, count, (unsigned)S_DECOR_ROW_MAJOR, 0)) {
		fputs("[matrix-layout] a column-major matrix is marked RowMajor\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[matrix-layout] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
