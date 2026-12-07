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

#include <acltest/srcdir.h>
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

/** join the source lines into one buffer. */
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
	const char*		ARG[] = {__ACLSPV_RSC_DIR "/test/comp-amd/grp-amd-nonuniform.1.3.c", ACLTEST_DEV_INC, ACLTEST_BUILD_INC};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	aclspv_compile_t	RET;
	acltest_spirv_stats	stats;
	unsigned		c_named;
	unsigned		c_other;

	static const char* const AMD_EXT	= "SPV_AMD_shader_ballot";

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
		return EXIT_FAILURE;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, 0, 0, ARG, 5, 0);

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
