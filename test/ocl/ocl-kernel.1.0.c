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

/** an OpenCL Kernel entry point: the C parameters ARE the kernel arguments.
 *
 * each parameter is an OpFunctionParameter, never a module-scope variable and
 * never a descriptor binding. pointer arguments are CrossWorkgroup (global),
 * Workgroup (local) or UniformConstant (constant); scalar and struct
 * arguments are by value. the Kernel may omit its workgroup size, but this
 * one declares it.
 * */
static const char* const s_lines[] = {
"typedef unsigned int u32;\n",
"typedef unsigned long u64;\n",
"typedef u64 u64x3 __attribute__((ext_vector_type(3)));\n",
"#define AC(a) __attribute__((annotate(a)))\n",
"struct S { u32 a; };\n",
"AC(\"aclspv_execmodel(6)\")\n",
"AC(\"aclspv_wrkgroup_size(2,1,1)\")\n",
"void k(\n",
"    AC(\"aclspv_storage_class(1)\") AC(\"aclspv_bltin(28)\") u64x3 *gid,\n",
"    AC(\"aclspv_storage_class(1)\") AC(\"aclspv_bltin(27)\") u64x3 *lid,\n",
"    AC(\"aclspv_storage_class(1)\") AC(\"aclspv_bltin(31)\") u64x3 *gsize,\n",
"    AC(\"aclspv_storage_class(1)\") AC(\"aclspv_bltin(24)\") u64x3 *nwg,\n",
"    AC(\"aclspv_storage_class(1)\") AC(\"aclspv_bltin(26)\") u64x3 *wgid,\n",
"    AC(\"aclspv_storage_class(1)\") AC(\"aclspv_bltin(33)\") u64x3 *goff,\n",
"    AC(\"aclspv_storage_class(1)\") AC(\"aclspv_bltin(30)\") u32 *wd,\n",
"    AC(\"aclspv_storage_class(1)\") AC(\"aclspv_bltin(34)\") u64 *glin,\n",
"    AC(\"aclspv_storage_class(1)\") AC(\"aclspv_bltin(29)\") u64 *lidx,\n",
"    AC(\"aclspv_storage_class(1)\") AC(\"aclspv_bltin(25)\") u64x3 lsize,\n",
"    AC(\"aclspv_storage_class(5)\") u32 *out,\n",
"    AC(\"aclspv_storage_class(5)\") u32 *in,\n",
"    AC(\"aclspv_storage_class(0)\") u32 *cst,\n",
"    AC(\"aclspv_storage_class(4)\") u32 *local,\n",
"    u32 n,\n",
"    struct S s\n",
") {\n",
"    out[0] = (u32)(*gid)[0] + (u32)(*lid)[1] + (u32)(*gsize)[2]\n",
"        + (u32)(*nwg)[0] + (u32)(*wgid)[0]\n",
"        + (u32)(*goff)[0] + *wd + (u32)*glin + (u32)*lidx\n",
"        + (u32)lsize[0] + in[0] + cst[0] + local[0] + n + s.a;\n",
"    out[1] = (u32)gid[0][0];\n",
"    lsize[0] = 7;\n",
"    {\n",
"        u64x3 *lp = &lsize;\n",
"        out[2] = (u32)(*lp)[0] + (u32)lsize[1];\n",
"    }\n",
"}\n",
};
static char s_src[2048];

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

static unsigned s_count_ptr_storage(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		aclspv_wrd_t		c_storage
		) {
	aclspv_wrdcount_t i = 5;
	unsigned n = 0;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return n;

		if((unsigned)(rd[i] & 0xffff) == (unsigned)SpvOpTypePointer
				&& wc == 4 && rd[i + 2] == c_storage)
			++n;

		i += wc;
	}

	return n;
}

static unsigned s_count_var_storage(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		aclspv_wrd_t		c_storage
		) {
	aclspv_wrdcount_t i = 5;
	unsigned n = 0;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return n;

		if((unsigned)(rd[i] & 0xffff) == (unsigned)SpvOpVariable
				&& wc == 4 && rd[i + 3] == c_storage)
			++n;

		i += wc;
	}

	return n;
}

static unsigned s_count_decor(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		aclspv_wrd_t		c_decor
		) {
	aclspv_wrdcount_t i = 5;
	unsigned n = 0;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return n;

		if((unsigned)(rd[i] & 0xffff) == (unsigned)SpvOpDecorate
				&& wc >= 3 && rd[i + 2] == c_decor)
			++n;

		i += wc;
	}

	return n;
}

static unsigned s_entry_iface_count(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c
		) {
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return 0;

		if((unsigned)(rd[i] & 0xffff) == (unsigned)SpvOpEntryPoint
				&& rd[i + 1] == (aclspv_wrd_t)SpvExecutionModelKernel)
			return wc > 4 ? wc - 4 : 0;

		i += wc;
	}

	return 0;
}

static unsigned s_count_bind_decor(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c
		) {
	aclspv_wrdcount_t i = 5;
	unsigned n = 0;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return n;

		if((unsigned)(rd[i] & 0xffff) == (unsigned)SpvOpDecorate
				&& wc == 4
				&& (rd[i + 2] == (aclspv_wrd_t)SpvDecorationDescriptorSet
					|| rd[i + 2] == (aclspv_wrd_t)SpvDecorationBinding))
			++n;

		i += wc;
	}

	return n;
}

static int s_has_kernel_entry(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c
		) {
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return 0;

		if((unsigned)(rd[i] & 0xffff) == (unsigned)SpvOpEntryPoint
				&& wc >= 4
				&& rd[i + 1] == (aclspv_wrd_t)SpvExecutionModelKernel)
			return 1;

		i += wc;
	}

	return 0;
}

static int s_has_local_size(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c
		) {
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return 0;

		if((unsigned)(rd[i] & 0xffff) == (unsigned)SpvOpExecutionMode
				&& wc == 6
				&& rd[i + 2] == (aclspv_wrd_t)SpvExecutionModeLocalSize
				&& rd[i + 3] == 2
				&& rd[i + 4] == 1
				&& rd[i + 5] == 1)
			return 1;

		i += wc;
	}

	return 0;
}

int main(void) {
	struct CXUnsavedFile	files[1];
	const char*		ARG[] = {"main.c"};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	acltest_spirv_stats	stats;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	aclspv_compile_t	RET;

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
		fputs("[ocl-kernel] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, files, 1, ARG, 1, 0);

	if(!CTX.m_err)
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);

	printf("aclspv_compile: %d\n", (int)RET);
	printf("output spirv: %p, %u\n", (void*)spirv, count);

	if(RET != ACLSPV_COMPILE_OK || !spirv) {
		fprintf(stderr, "[ocl-kernel] compile failed: %d\n", (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[ocl-kernel] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		const unsigned c_param = s_count_op(
				spirv, count, (unsigned)SpvOpFunctionParameter);
		const unsigned c_signed = s_count_signed_int(spirv, count);
		const unsigned c_global = s_count_ptr_storage(
				spirv, count, (aclspv_wrd_t)SpvStorageClassCrossWorkgroup);
		const unsigned c_local = s_count_ptr_storage(
				spirv, count, (aclspv_wrd_t)SpvStorageClassWorkgroup);
		const unsigned c_const = s_count_ptr_storage(
				spirv, count, (aclspv_wrd_t)SpvStorageClassUniformConstant);
		const unsigned c_bind = s_count_bind_decor(spirv, count);
		const unsigned c_input = s_count_var_storage(
				spirv, count, (aclspv_wrd_t)SpvStorageClassInput);
		const unsigned c_builtin = s_count_decor(
				spirv, count, (aclspv_wrd_t)SpvDecorationBuiltIn);
		const unsigned c_iface = s_entry_iface_count(spirv, count);
		const unsigned c_comp = s_count_op(
				spirv, count, (unsigned)SpvOpConstantComposite);

		printf("param=%u signed=%u global=%u local=%u const=%u bind=%u "
				"input=%u builtin=%u iface=%u\n"
				, c_param, c_signed, c_global, c_local, c_const, c_bind
				, c_input, c_builtin, c_iface);

		if(c_param != 6 || c_signed || !c_global || !c_local || !c_const
				|| c_bind || c_input != 9 || c_builtin != 10 || c_iface != 9
				|| c_comp != 1) {
			fputs("[ocl-kernel] the Kernel argument shape is wrong\n", stderr);
			free(spirv);
			return EXIT_FAILURE;
		}
	}

	if(!s_has_kernel_entry(spirv, count)) {
		fputs("[ocl-kernel] the Kernel OpEntryPoint is missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_has_local_size(spirv, count)) {
		fputs("[ocl-kernel] LocalSize 2 1 1 is missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[ocl-kernel] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
