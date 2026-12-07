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
 * the PARTITIONED subgroup family has two extension spellings for one thing.
 *
 * `SPV_NV_shader_subgroup_partitioned` is the NVIDIA one — the pre-ratification
 * name — and `SPV_EXT_shader_subgroup_partitioned` the vendor-neutral one. they
 * define the SAME instruction (`5296`) and the SAME capability (`5297`); the
 * SPIR-V headers name the enumerants `...EXT` and keep the NV names as aliases.
 *
 * so a caller who declared the NV spelling has already met the requirement, and
 * the compiler must not insist on adding the EXT one — which is exactly what
 * `ACLSPV_CTX_FLAG0_EXPLICIT_EXTENSION` turns into a rejection. this case
 * declares the NV name and owns its extensions, and expects the call to go
 * through.
 *
 * the declared extension is the one the module carries: nothing is added behind
 * the caller's back. the module is also handed to spirv-val by the test target,
 * which settles that the NV spelling really does describe this instruction.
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
	const char*		ARG[] = {__ACLSPV_RSC_DIR "/test/comp-nv/group-partition-nv.1.3.c", ACLTEST_DEV_INC, ACLTEST_BUILD_INC};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	aclspv_compile_t	RET;
	acltest_spirv_stats	stats;
	unsigned		c_named;
	unsigned		c_other;

	static const char* const NV_EXT
		= "SPV_NV_shader_subgroup_partitioned";

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0		= (ACLSPV_CTX_FLAG0_SYMBOL | ACLSPV_CTX_FLAG0_VENDOR_NV)
		| ACLSPV_CTX_FLAG0_EXPLICIT_EXTENSION;
	usrcfg.m_ver_spv	= aclspv_ver_spv(1, 3);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[partition-nv] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	/** the caller owns its extensions: the NV spelling is the one on offer. */
	if(!aclspv_add_extension_from_ctx(&CTX, NV_EXT)) {
		fputs("[partition-nv] cannot declare the extension\n", stderr);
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
		fputs("[partition-nv] compile produced no spir-v\n", stderr);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[partition-nv] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	/** the capability is the family's, whichever spelling named it. */
	if(!s_has_capability(spirv, count,
				(unsigned)SpvCapabilityGroupNonUniformPartitionedNV)) {
		fputs("[partition-nv] the module does not declare the partitioned capability\n"
				, stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_count_op(spirv, count,
				(unsigned)SpvOpGroupNonUniformPartitionNV) != 1) {
		fputs("[partition-nv] the module does not carry the partition instruction\n"
				, stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	/** the caller's extension, and nothing the compiler added beside it. */
	if(s_ext(spirv, count, NV_EXT, &c_named, &c_other) != 0
			|| c_named != 1u || c_other) {
		fprintf(stderr
				, "[partition-nv] the module names the NV extension %u time(s) and others %u\n"
				, c_named, c_other);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[partition-nv] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
