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

/** a POINTER-typed local variable: `i32* q; q = &a[1];`.
 *
 * the register holds a VALUE, and a chain over it roots on that value
 * (`s_regview_base`), so the variable needs no storage of its own — which is
 * what makes it representable at all: spir-v's Logical addressing lets no
 * Function variable hold a `ptr<Function, T>`. before that, the module carried
 * the OpVariable a validator refuses, or indexed the VARIABLE instead of the
 * pointer it holds.
 *
 * a DYNAMIC index over the variable steps the pointer it carries: the lane
 * reads that VALUE, so no storage is involved and the step is an
 * `OpPtrAccessChain` like any other.
 * */
static const char* const s_head[] = {
"typedef int i32;\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
"void t(__attribute__((annotate(\"aclspv_storage_class(12)\"))) i32* io) {\n",
"    i32 a[4];\n",
"    i32* q;\n",
"    int i;\n",
"    i = io[0];\n",
"    a[0] = 1; a[1] = 2; a[2] = 3;\n",
"    q = &a[1];\n",
"    io[1] = q[0];\n",
"    q[0] = 9;\n",
"    io[2] = q[0];\n",
"    io[3] = a[1];\n",
};
static const char* const K_DYN[] = {	"    io[4] = q[i];\n", "}\n" };
static const char* const K_STEP[] = {
"    q[1] = 11;\n",
"    io[4] = a[2];\n",
"    q = &a[2];\n",
"    io[5] = q[0];\n",
"}\n",
};
static char s_src[4096];

/** the number of `OpVariable`s whose type points at a POINTER: the module must
 * not carry one. */
static int s_ptr_var_count(const aclspv_wrd_t* rd, aclspv_wrdcount_t c) {
	aclspv_wrdcount_t	i = 5;
	int			n = 0;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);
		const unsigned op = (unsigned)(rd[i] & 0xffff);

		if(!wc || i + wc > c)
			return n;

		/** OpVariable: opcode, result type, result id, storage class. the
		 * result type's pointee is another pointer for the shape we refuse. */
		if(op == (unsigned)SpvOpVariable && wc == 4) {
			aclspv_wrdcount_t j = 5;

			while(j < c) {
				const unsigned wj = (unsigned)(rd[j] >> 16);

				if(!wj || j + wj > c)
					break;

				if((rd[j] & 0xffff) == (aclspv_wrd_t)SpvOpTypePointer) {
					if(rd[j + 1] == rd[i + 1])
						++n;

					break;
				}

				j += wj;
			}
		}

		i += wc;
	}

	return n;
}

static aclspv_compile_t s_build(
		const aclspv_wrd_t	c_mdl_addr,
		const char* const*	c_kernel,
		const unsigned		c_n,
		const char* const	c_out,
		int* ae2f_restrict	r_ptr_var,
		aclspv_wrdcount_t* ae2f_restrict	r_count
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
		fputs("[ptr-var] init failed\n", stderr);
		return ACLSPV_COMPILE_CXTP_ZERO;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, files, 2, ARG, 1, 0);

	if(!CTX.m_err) {
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);
	}

	RET = CTX.m_err;
	*r_ptr_var = 0;
	*r_count = 0;

	if(!RET && spirv) {
		*r_count = count;
		*r_ptr_var = s_ptr_var_count(spirv, count);

		if(c_out) {
			FILE* const fp = fopen(c_out, "wb");

			if(!fp) {
				fprintf(stderr, "[ptr-var] cannot write %s\n", c_out);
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
	int			ptr_var = 0;
	aclspv_compile_t	RET;

	/** LOGICAL: `q = &a[1]` and `q[0]`, read and written. */
	{
		static const char* const K_END[] = { "}\n", "" };

		RET = s_build((aclspv_wrd_t)SpvAddressingModelLogical, K_END
				, (unsigned)(sizeof(K_END) / sizeof(K_END[0]))
				, ACLTEST_OUT, &ptr_var, &count);
		printf("aclspv_compile logical: %d\n", (int)RET);
		printf("output spirv: %u words\n", (unsigned)count);
		printf("pointer variables: %d\n", ptr_var);

		if(RET != ACLSPV_COMPILE_OK) {
			fprintf(stderr, "[ptr-var] logical compile failed: %d\n", (int)RET);
			return EXIT_FAILURE;
		}

		if(ptr_var) {
			fputs("[ptr-var] the module holds a pointer-typed variable\n", stderr);
			return EXIT_FAILURE;
		}
	}

	/** PHYSICAL: a constant index steps the pointer the variable carries. */
	RET = s_build((aclspv_wrd_t)SpvAddressingModelPhysical64, K_STEP
			, (unsigned)(sizeof(K_STEP) / sizeof(K_STEP[0])), 0
			, &ptr_var, &count);
	printf("aclspv_compile physical step: %d\n", (int)RET);

	if(RET != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[ptr-var] physical step failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	/** a DYNAMIC index over the variable: the step reads the pointer the
	 * variable CARRIES, which is the value lane — no storage involved. */
	RET = s_build((aclspv_wrd_t)SpvAddressingModelPhysical64, K_DYN
			, (unsigned)(sizeof(K_DYN) / sizeof(K_DYN[0])), 0
			, &ptr_var, &count);
	printf("aclspv_compile physical dynamic: %d\n", (int)RET);

	if(RET != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[ptr-var] a dynamic index over a pointer variable "
				"failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
