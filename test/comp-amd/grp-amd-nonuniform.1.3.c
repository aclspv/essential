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
 * See the License for the full license text, including LLVM Exceptions.
 */

#include <aclspv.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <acltest/onefile.h>
#include <acltest/spirv.h>

/**
 * the AMD VENDOR group forms: `aclspv_grp_iadd_nonuniform` and its relatives.
 *
 * `OpGroupIAddNonUniformAMD` is the vendor's OWN opcode — it is not an alias of
 * anything, unlike the NVIDIA partitioned spelling — so it exists only when the
 * build opted into `ACLSPV_SUPPORT_AMD`.
 *
 * its capability and its extension are NEVER added by the compiler: the caller
 * owns the vendor extension and declares it BEFORE the build, and a missing one
 * is a hard rejection. that includes what the `Operation` operand needs, which
 * is `Kernel` or `GroupNonUniformArithmetic` or `GroupNonUniformBallot`.
 *
 * the non-uniform route is the one this case takes, so the module is 1.3.
 * `Kernel` would keep it at 1.0 and is no help in practice: a Kernel module
 * forbids SIGNED integer types, and an ordinary shader source is full of them.
 *
 * the module carries the caller's `OpExtension "SPV_AMD_shader_ballot"` and the
 * `Groups` capability beside `Kernel`, and is handed to spirv-val by the test
 * target, which settles that this shape is a valid module.
 * */
static const char* const S_SRC_GRP_AMD[] = {
"typedef unsigned int u32;\n",

/** the declaration is the USER's: a lowered name is never defined. */
"u32 aclspv_grp_iadd_nonuniform(u32 e, u32 op, u32 x);\n",
"u32 aclspv_grp_umax_nonuniform(u32 e, u32 op, u32 x);\n",

"__attribute__((annotate(\"aclspv_wrkgroup_size(1, 1, 1)\")))\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"void t_grp_amd(\n",
"    __attribute__((annotate(\"aclspv_storage_class(4)\"))) u32* w\n",
") {\n",
"    *w = aclspv_grp_iadd_nonuniform(2, 0, *w)\n",
"        + aclspv_grp_umax_nonuniform(2, 0, *w);\n",
"}\n"
};

/** join the source lines into one buffer. */
static char* s_join(
		const char* const*	rd_part,
		size_t			c_part
		) {
	size_t	total = 0;
	size_t	off = 0;
	size_t	i;
	char*	buf;

	for(i = 0; i < c_part; ++i)
		total += strlen(rd_part[i]);

	buf = (char*)malloc(total + 1);
	if(!buf)
		return 0;

	for(i = 0; i < c_part; ++i) {
		const size_t n = strlen(rd_part[i]);

		memcpy(&buf[off], rd_part[i], n);
		off += n;
	}

	buf[off] = '\0';
	return buf;
}

/** true when the module declares `c_cap`. */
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

/** count the OpExtension instructions naming `c_ext`, and the others. */
static int s_ext(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		const char*		c_ext,
		unsigned* ae2f_restrict	r_named,
		unsigned* ae2f_restrict	r_other
		) {
	aclspv_wrdcount_t i = 5;

	*r_named = 0;
	*r_other = 0;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return -1;

		if((unsigned)(rd[i] & 0xffff) == (unsigned)SpvOpExtension) {
			const char* const S = (const char*)(const void*)&rd[i + 1];

			if(!strncmp(S, c_ext, strlen(c_ext)))
				++*r_named;
			else
				++*r_other;
		}

		i += wc;
	}

	return 0;
}

int main(void);

int main(void) {
	struct CXUnsavedFile	files[2];
	const char*		ARG[] = {"main.c"};
	char*			src;
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	aclspv_compile_t	RET;
	acltest_spirv_stats	stats;
	unsigned		c_named;
	unsigned		c_other;

	static const char* const AMD_EXT	= "SPV_AMD_shader_ballot";

	acltestcfg();

	src = s_join(S_SRC_GRP_AMD,
			sizeof(S_SRC_GRP_AMD) / sizeof(S_SRC_GRP_AMD[0]));
	if(!src) {
		fputs("[grp-amd] cannot join the source\n", stderr);
		return EXIT_FAILURE;
	}

	files[0].Contents	= src;
	files[0].Filename	= "main.c";
	files[0].Length		= (unsigned long)strlen(src);

	files[1].Contents	= s_oclbase;
	files[1].Filename	= "opencl-c-base.h";
	files[1].Length		= sizeof(s_oclbase) - 1;

	memset(&usrcfg, 0, sizeof(usrcfg));
	/** the EXTENSION is the caller's, so the build must not add one behind its
	 * back. capabilities are NOT put under the same flag: the compiler adds the
	 * ones a type needs (`Shader`, `Float64`, ...) and only the two vendor-side
	 * ones are the caller's. */
	usrcfg.m_flag0		= (ACLSPV_CTX_FLAG0_SYMBOL | ACLSPV_CTX_FLAG0_VENDOR_AMD)
		| ACLSPV_CTX_FLAG0_EXPLICIT_EXTENSION;
	usrcfg.m_ver_spv	= aclspv_ver_spv(1, 3);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[grp-amd] init failed\n", stderr);
		free(src);
		return EXIT_FAILURE;
	}

	/** the caller owns its vendor pieces: they are declared, never added.
	 * `Groups` is the instruction's capability; `GroupNonUniformArithmetic` —
	 * and its prerequisite — is what the `Operation` operand needs. */
	if(!aclspv_add_extension_from_ctx(&CTX, AMD_EXT)
			|| !aclspv_add_capability_from_ctx(&CTX, SpvCapabilityGroups)
			|| !aclspv_add_capability_from_ctx(
				&CTX, SpvCapabilityGroupNonUniformArithmetic)
			|| !aclspv_add_capability_from_ctx(
				&CTX, SpvCapabilityGroupNonUniform)) {
		fputs("[grp-amd] cannot declare the vendor pieces\n", stderr);
		aclspv_fini_ctx(&CTX);
		free(src);
		return EXIT_FAILURE;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, files, 2, ARG, 1, 0);
	free(src);

	if(!CTX.m_err) {
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);
	}

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);

	printf("aclspv_compile: %d\n", (int)RET);
	printf("output spirv: %p, %u\n", (void*)spirv, count);

	if(RET != ACLSPV_COMPILE_OK) {
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!spirv) {
		fputs("[grp-amd] compile produced no spir-v\n", stderr);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[grp-amd] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_has_capability(spirv, count, (unsigned)SpvCapabilityGroups)
			|| !s_has_capability(spirv, count,
				(unsigned)SpvCapabilityGroupNonUniformArithmetic)) {
		fputs("[grp-amd] the module does not declare the vendor-side capabilities\n"
				, stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	/** the vendor opcodes, one of each: they are the vendor's OWN, so this is
	 * what says the lane reached them rather than some alias. */
	if(acltest_spirv_count_op(spirv, count,
				(unsigned)SpvOpGroupIAddNonUniformAMD) != 1
			|| acltest_spirv_count_op(spirv, count,
				(unsigned)SpvOpGroupUMaxNonUniformAMD) != 1) {
		fputs("[grp-amd] the module does not carry both vendor instructions\n"
				, stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	/** the caller's extension, and nothing the compiler added beside it. */
	if(s_ext(spirv, count, AMD_EXT, &c_named, &c_other) != 0
			|| c_named != 1u || c_other) {
		fprintf(stderr
				, "[grp-amd] the module names the AMD extension %u time(s) and others %u\n"
				, c_named, c_other);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[grp-amd] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
