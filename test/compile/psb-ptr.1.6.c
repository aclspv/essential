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

/** Vulkan physical pointer arithmetic, with the right physical model:
 * `PhysicalStorageBuffer64` and `PhysicalStorageBuffer`.
 *
 * every load/store through such a pointer must name `Aligned`; the pointer
 * step is `OpPtrAccessChain`, and the pointer type carries the derived
 * `ArrayStride`. a dummy GLCompute entry point keeps `Linkage` out of the
 * module, so it is valid for the Vulkan environment too.
 * */
static const char* const s_lines[] = {
"typedef unsigned int u32;\n",
"#define AC(a) __attribute__((annotate(a)))\n",
"u32 second(AC(\"aclspv_storage_class(5349)\") u32 *p) {\n",
"    return p[1];\n",
"}\n",
"void third(AC(\"aclspv_storage_class(5349)\") u32 *p, u32 v) {\n",
"    p[1] = v;\n",
"}\n",
"AC(\"aclspv_execmodel(5)\")\n",
"AC(\"aclspv_wrkgroup_size(1,1,1)\")\n",
"void entry(void) { }\n",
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

/** number of aligned OpLoad / OpStore instructions. */
static unsigned s_count_aligned(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c
		) {
	aclspv_wrdcount_t i = 5;
	unsigned n = 0;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);
		const unsigned op = (unsigned)(rd[i] & 0xffff);

		if(!wc || i + wc > c)
			return n;

		if(op == (unsigned)SpvOpLoad && wc >= 6
				&& (rd[i + 4] & SpvMemoryAccessAlignedMask))
			++n;
		else if(op == (unsigned)SpvOpStore && wc >= 5
				&& (rd[i + 3] & SpvMemoryAccessAlignedMask))
			++n;

		i += wc;
	}

	return n;
}

static unsigned s_count_psb_pointer(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c
		) {
	aclspv_wrdcount_t i = 5;
	unsigned n = 0;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return n;

		if((unsigned)(rd[i] & 0xffff) == (unsigned)SpvOpTypePointer
				&& wc == 4
				&& rd[i + 2] == (aclspv_wrd_t)SpvStorageClassPhysicalStorageBuffer)
			++n;

		i += wc;
	}

	return n;
}

static int s_has_capability(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		unsigned		c_cap
		) {
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return 0;

		if((unsigned)(rd[i] & 0xffff) == (unsigned)SpvOpCapability
				&& wc == 2 && rd[i + 1] == (aclspv_wrd_t)c_cap)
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
	usrcfg.m_mdl_mem	= SpvMemoryModelVulkan;
	usrcfg.m_mdl_addr	= SpvAddressingModelPhysicalStorageBuffer64;
	usrcfg.m_ver_spv	= aclspv_ver_spv(1, 6);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[psb-ptr] init failed\n", stderr);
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
		fprintf(stderr, "[psb-ptr] compile failed: %d\n", (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[psb-ptr] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		const unsigned c_step = s_count_op(
				spirv, count, (unsigned)SpvOpPtrAccessChain);
		const unsigned c_aligned = s_count_aligned(spirv, count);
		const unsigned c_ptr = s_count_psb_pointer(spirv, count);

		printf("step=%u aligned=%u psb_ptr=%u\n"
				, c_step, c_aligned, c_ptr);

		if(!c_step || c_aligned < 2 || !c_ptr) {
			fputs("[psb-ptr] the physical pointer shape is incomplete\n"
					, stderr);
			free(spirv);
			return EXIT_FAILURE;
		}
	}

	if(!s_has_capability(spirv, count,
				(unsigned)SpvCapabilityPhysicalStorageBufferAddresses)) {
		fputs("[psb-ptr] PhysicalStorageBufferAddresses is missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[psb-ptr] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
