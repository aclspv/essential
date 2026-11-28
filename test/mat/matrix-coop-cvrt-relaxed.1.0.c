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

/** `aclspv_matcvrt` converting between two COOPERATIVE matrices.
 *
 * `SPV_EXT_cooperative_matrix_maintenance1` relaxes `Op[F,S,U]Convert` here:
 * the component may change — that is what the instruction names — and the USE
 * may change with it, in the one direction the extension allows (an
 * accumulator to A or B, and the reverse). a decorated conversion transposes as
 * well, and then the operand must be an accumulator and the result A or B.
 * */
static const char* const s_lines[] = {
"typedef float f32;\n",
"typedef _Float16 f16;\n",
"typedef f32 f32x4 __attribute__((ext_vector_type(4)));\n",
"typedef f16 f16x4 __attribute__((ext_vector_type(4)));\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #2)\")))\n",
"    struct { f32x4 c[4]; } acc_f32;\n",
"typedef __attribute__((annotate(\"aclspv_mat_coop(#3, #0)\")))\n",
"    struct { f16x4 c[4]; } a_f16;\n",
"acc_f32 aclspv_coopload_acc(const f32* p) __attribute__((overloadable));\n",
"void aclspv_coopstore_a(f16* p, a_f16 m) __attribute__((overloadable));\n",
"a_f16 aclspv_matcvrt(acc_f32 m) __attribute__((overloadable));\n",
"a_f16 aclspv_matcvrt_t(acc_f32 m)\n",
"    __attribute__((overloadable))\n",
"    __attribute__((annotate(\"aclspv_mat_coop_transpose\")));\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
"void t(\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) f32* in,\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) f16* out\n",
") {\n",
"    acc_f32 m;\n",
"    a_f16 a;\n",
"    a_f16 b;\n",
"    m = aclspv_coopload_acc(in);\n",
"    a = aclspv_matcvrt(m);\n",
"    aclspv_coopstore_a(out, a);\n",
"    b = aclspv_matcvrt_t(m);\n",
"    aclspv_coopstore_a(out, b);\n",
"}\n",
};
static char s_src[2048];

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
	struct CXUnsavedFile	files[2];
	const char*		ARG[] = {"main.c"};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	aclspv_compile_t	RET;
	acltest_spirv_stats	stats;

	acltestcfg();
	acltest_concat(s_src, s_lines, (unsigned)(sizeof(s_lines) / sizeof(s_lines[0])));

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
	usrcfg.m_ver_spv	= aclspv_ver_spv(1, 6);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[matrix-coop-cvrt-relaxed] init failed\n", stderr);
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
		fprintf(stderr, "[matrix-coop-cvrt-relaxed] compile failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	if(!spirv) {
		fputs("[matrix-coop-cvrt-relaxed] compile produced no spir-v\n", stderr);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[matrix-coop-cvrt-relaxed] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	/** the RELAXED conversion is what the extension exists for: it must say so
	 * in the module. */
	if(!s_has_ext(spirv, count, "SPV_EXT_cooperative_matrix_maintenance1")) {
		fputs("[matrix-coop-cvrt-relaxed] the extension is not declared\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_has_cap(spirv, count, (unsigned)SpvCapabilityCooperativeMatrixConversionsEXT)) {
		fputs("[matrix-coop-cvrt-relaxed] the capability is not declared\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	/** two conversions: plain and transposing. */
	if(s_count_op(spirv, count, (unsigned)SpvOpFConvert) != 2) {
		fputs("[matrix-coop-cvrt-relaxed] the conversions are missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_count_op(spirv, count, (unsigned)SpvOpDecorate)) {
		fputs("[matrix-coop-cvrt-relaxed] the transposing conversion is not decorated\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[matrix-coop-cvrt-relaxed] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
