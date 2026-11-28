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

/** POINTER ARITHMETIC, and the addressing model that decides it.
 *
 * `p[i]` on a pointer to ONE element steps by the pointee's size — a step a
 * LOGICAL pointer has no size for, so there it is refused. a PHYSICAL model
 * gives the pointer a size, its type carries the derived `ArrayStride`, and
 * `OpPtrAccessChain` names the step.
 *
 * the stride is DERIVED, never spelled: it is the pointee's size under the
 * declaration's layout, so one pointer type has exactly one, and the module
 * this file writes carries it as a decoration on that type.
 *
 * `PhysicalStorageBuffer64` reserves the step to `PhysicalStorageBuffer`
 * pointers, so a buffer argument of another class is a hard error there.
 * */
static const char* const s_head[] = {
"typedef float f4 __attribute__((ext_vector_type(4)));\n",
"f4 second(f4* p __attribute__((annotate(\"aclspv_storage_class(12)\")))) {\n",
"    return p[1];\n",
"}\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
"void t(\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) f4* in,\n",
"    __attribute__((annotate(\"aclspv_storage_class(12)\"))) f4* out\n",
") {\n",
"    *out = second(in);\n",
"}\n",
};
static char s_src[2048];

/** the words of the FIRST `OpDecorate <c_target> ArrayStride <n>`, or 0. */
static aclspv_wrd_t s_arr_stride(const aclspv_wrd_t* rd, aclspv_wrdcount_t c) {
	aclspv_wrdcount_t	i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);
		const unsigned op = (unsigned)(rd[i] & 0xffff);

		if(!wc || i + wc > c)
			return 0;

		if(op == (unsigned)SpvOpDecorate && wc == 4
				&& rd[i + 2] == (aclspv_wrd_t)SpvDecorationArrayStride)
			return rd[i + 3];

		i += wc;
	}

	return 0;
}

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
		const char* const		c_out,
		unsigned* ae2f_restrict	r_step,
		aclspv_wrd_t* ae2f_restrict	r_stride,
		aclspv_wrdcount_t* ae2f_restrict	r_count
		) {
	struct CXUnsavedFile	files[2];
	const char*		ARG[] = {"main.c"};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_compile_t	RET;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;

	acltestcfg();
	acltest_concat(s_src, s_head, (unsigned)(sizeof(s_head) / sizeof(s_head[0])));

	files[0].Contents	= s_src;
	files[0].Filename	= "main.c";
	files[0].Length		= (unsigned long)strlen(s_src);

	files[1].Contents	= s_oclbase;
	files[1].Filename	= "opencl-c-base.h";
	files[1].Length		= sizeof(s_oclbase) - 1;

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0		= ACLSPV_CTX_FLAG0_SYMBOL;
	usrcfg.m_mdl_mem	= SpvMemoryModelVulkan;
	usrcfg.m_mdl_addr	= c_mdl_addr;
	usrcfg.m_ver_spv	= aclspv_ver_spv(1, 6);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[ptr-arith-physical] init failed\n", stderr);
		return ACLSPV_COMPILE_CXTP_ZERO;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, files, 2, ARG, 1, 0);

	if(!CTX.m_err) {
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);
	}

	RET = CTX.m_err;
	*r_step = 0;
	*r_stride = 0;
	*r_count = 0;

	if(!RET && spirv) {
		*r_count = count;
		*r_step = s_count_op(spirv, count, (unsigned)SpvOpPtrAccessChain);
		*r_stride = s_arr_stride(spirv, count);

		if(c_out) {
			FILE* const fp = fopen(c_out, "wb");

			if(!fp) {
				fprintf(stderr, "[ptr-arith-physical] cannot write %s\n", c_out);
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
	unsigned		step = 0;
	aclspv_wrd_t		stride = 0;
	aclspv_compile_t	RET;

	/** LOGICAL: a pointer is abstract, and no instruction names a step. */
	RET = s_build((aclspv_wrd_t)SpvAddressingModelLogical, 0
			, &step, &stride, &count);
	printf("aclspv_compile logical: %d\n", (int)RET);

	if(!RET) {
		fputs("[ptr-arith-physical] logical addressing allowed a pointer step, "
				"which it has no instruction for\n", stderr);
		return EXIT_FAILURE;
	}

	/** PHYSICAL64: the pointer has a size, and `OpPtrAccessChain` steps it. */
	RET = s_build((aclspv_wrd_t)SpvAddressingModelPhysical64, ACLTEST_OUT
			, &step, &stride, &count);
	printf("aclspv_compile physical64: %d\n", (int)RET);
	printf("output spirv: %u words\n", (unsigned)count);
	printf("ptr access chain: %u\n", step);
	printf("array stride: %u\n", (unsigned)stride);

	if(RET != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[ptr-arith-physical] compile failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	if(!step) {
		fputs("[ptr-arith-physical] the pointer step is missing\n", stderr);
		return EXIT_FAILURE;
	}

	/** the step is `sizeof(f4)`: the stride is DERIVED from the pointee, and
	 * a validator cannot check that for us. */
	if(stride != 16) {
		fprintf(stderr, "[ptr-arith-physical] the derived stride is %u, not 16\n"
				, (unsigned)stride);
		return EXIT_FAILURE;
	}

	/** PhysicalStorageBuffer64: only a PhysicalStorageBuffer pointer steps, and
	 * these arguments name StorageBuffer. */
	step = 0;
	stride = 0;
	count = 0;
	RET = s_build((aclspv_wrd_t)SpvAddressingModelPhysicalStorageBuffer64, 0
			, &step, &stride, &count);
	printf("aclspv_compile physical storage buffer: %d\n", (int)RET);

	if(RET != ACLSPV_COMPILE_PHYSICAL_PTR_ARITH_UNSUPPORTED) {
		fprintf(stderr, "[ptr-arith-physical] a StorageBuffer pointer stepped "
				"under PhysicalStorageBuffer64: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
