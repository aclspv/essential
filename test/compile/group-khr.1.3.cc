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
 * See the License for the full text, including LLVM Exceptions.
 */

#include <aclspv.hh>
#include <fstream>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <acltest/srcdir.h>
#include <acltest/compile.h>
#include <acltest/spirv.h>

#include <ae2f/Keys.h>

/** the KHR uniform arithmetic family (`OpGroup*KHR`) and the legacy KHR
 * subgroup ballot/vote family (`OpSubgroup*KHR`). */

static int s_has_capability(
		const aclspv::wrd_t*	rd,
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

static int s_has_extension(
		const aclspv::wrd_t*	rd,
		aclspv_wrdcount_t	c,
		const char*		c_ext
		) {
	const aclspv_wrdcount_t LEN
		= (aclspv_wrdcount_t)((strlen(c_ext) + 1u + 3u) / 4u);
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return 0;

		if((unsigned)(rd[i] & 0xffff) == (unsigned)SpvOpExtension
				&& wc == 1u + LEN) {
			const char* const S = (const char*)(const void*)&rd[i + 1];

			if(!strncmp(S, c_ext, strlen(c_ext)))
				return 1;
		}

		i += wc;
	}

	return 0;
}

int main(void);

int main(void) {
	const char*		ARG[] = {__ACLSPV_RSC_DIR "/test/compile/group-khr.1.3.c", "-I", __ACLSPV_RSC_DIR "/inc", "-I", __ACLSPV_BUILD_DIR "/3rdinc"};
	aclspv_compile_t	RET;
	aclspv::wrd_t*		spirv0 = 0;
	aclspv_wrdcount_t	count = 0;
	acltest_spirv_stats	stats;
	unsigned		i;

	static const unsigned OPS[] = {
		SpvOpGroupIMulKHR, SpvOpGroupFMulKHR,
		SpvOpGroupBitwiseAndKHR, SpvOpGroupBitwiseOrKHR,
		SpvOpGroupBitwiseXorKHR, SpvOpGroupLogicalAndKHR,
		SpvOpGroupLogicalOrKHR, SpvOpGroupLogicalXorKHR,
		SpvOpSubgroupBallotKHR, SpvOpSubgroupFirstInvocationKHR,
		SpvOpSubgroupReadInvocationKHR,
		SpvOpSubgroupAllKHR, SpvOpSubgroupAnyKHR,
		SpvOpSubgroupAllEqualKHR
	};

	static const unsigned CAPS[] = {
		SpvCapabilityGroupUniformArithmeticKHR,
		SpvCapabilitySubgroupBallotKHR,
		SpvCapabilitySubgroupVoteKHR
	};

	static const char* const EXTS[] = {
		"SPV_KHR_uniform_group_instructions",
		"SPV_KHR_shader_ballot",
		"SPV_KHR_subgroup_vote"
	};

	{
		aclspv::ctx CTX(aclspv::usrcfg_t()
				.flag0(ACLSPV_CTX_FLAG0_SYMBOL)
				.spirv_ver(1, 3));

		RET = CTX.build3(NULL, 0, ARG, 3, 0);

		printf("aclspv_compile: %d\n", (int)RET);

		if(RET != ACLSPV_COMPILE_OK) {
			fprintf(stderr, "[group-khr] compile failed: %d\n", (int)RET);
			return EXIT_FAILURE;
		}

		RET = CTX.dump_output(count, spirv0);
		if(RET != ACLSPV_COMPILE_OK || !spirv0) {
			fprintf(stderr, "[group-khr] dump failed: %d\n", (int)RET);
			return EXIT_FAILURE;
		}
	}

	if(acltest_spirv_scan(spirv0, count, &stats) != 0) {
		fputs("[group-khr] malformed spir-v instruction stream\n", stderr);
		free(spirv0);
		return EXIT_FAILURE;
	}

	for(i = 0; i < (unsigned)(sizeof(CAPS) / sizeof(CAPS[0])); ++i) {
		if(!s_has_capability(spirv0, count, CAPS[i])) {
			fprintf(stderr, "[group-khr] no capability %u\n", CAPS[i]);
			free(spirv0);
			return EXIT_FAILURE;
		}
	}

	for(i = 0; i < (unsigned)(sizeof(EXTS) / sizeof(EXTS[0])); ++i) {
		if(!s_has_extension(spirv0, count, EXTS[i])) {
			fprintf(stderr, "[group-khr] no extension %s\n", EXTS[i]);
			free(spirv0);
			return EXIT_FAILURE;
		}
	}

	for(i = 0; i < (unsigned)(sizeof(OPS) / sizeof(OPS[0])); ++i) {
		if(acltest_spirv_count_op(spirv0, count, OPS[i]) != 1) {
			fprintf(stderr, "[group-khr] opcode %u count %u\n", OPS[i]
					, acltest_spirv_count_op(spirv0, count, OPS[i]));
			free(spirv0);
			return EXIT_FAILURE;
		}
	}

	{
		std::ofstream ofs(ACLTEST_OUT, std::ios::binary);

		if(!ofs.is_open()) {
			fprintf(stderr, "[group-khr] cannot write %s\n", ACLTEST_OUT);
			free(spirv0);
			return EXIT_FAILURE;
		}

		ofs.write(reinterpret_cast<char*>(spirv0),
				static_cast<std::streamsize>(
					static_cast<size_t>(count) * sizeof(aclspv::wrd_t)));
	}

	free(spirv0);
	return EXIT_SUCCESS;
}
