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

#include <acltest/srcdir.h>
#include <acltest/spirv.h>

/** `aclspv-dev/mesh.h` in the Vulkan lane.
 *
 * the emit is a STATEMENT lowered in place: the module must carry an
 * `OpEmitMeshTasksEXT` with the payload operand and no call for it; the
 * payload is the `TaskPayloadWorkgroupEXT` variable itself.
 * */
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
			return 0;

		if((unsigned)(rd[i] & 0xFFFFu) == c_op)
			++n;

		i += wc;
	}

	return n;
}

/** true when an OpEmitMeshTasksEXT has word count 5 and its payload operand is
 * the `TaskPayloadWorkgroupEXT` OpVariable. */
static int s_payload_ok(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c
		) {
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			break;

		if((unsigned)(rd[i] & 0xFFFFu) == (unsigned)SpvOpEmitMeshTasksEXT) {
			aclspv_wrd_t	pay;
			aclspv_wrdcount_t k;

			if(wc != 5)
				return 0;

			pay = rd[i + 4];

			for(k = 5; k < c; ) {
				const unsigned wc2 = (unsigned)(rd[k] >> 16);

				if(!wc2 || k + wc2 > c)
					break;

				/** OpVariable [op|4][result type][result][storage class] */
				if((unsigned)(rd[k] & 0xFFFFu)
						== (unsigned)SpvOpVariable
						&& wc2 >= 4
						&& rd[k + 2] == pay
						&& (unsigned)(rd[k + 3] & 0xFFFFu)
							== (unsigned)SpvStorageClassTaskPayloadWorkgroupEXT)
					return 1;

				k += wc2;
			}

			return 0;
		}

		i += wc;
	}

	return 0;
}

int main(void) {
	const char*		ARG[] = {
		__ACLSPV_RSC_DIR "/test/hdr/mesh.1.0.c",
		ACLTEST_DEV_INC, ACLTEST_BUILD_INC
	};
	/* two -I pairs after the source: 1 + 4 = 5 */
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	aclspv_compile_t	RET;
	acltest_spirv_stats	stats;

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0		= ACLSPV_CTX_FLAG0_SYMBOL;
	usrcfg.m_mdl_mem	= SpvMemoryModelVulkan;
	usrcfg.m_ver_spv	= aclspv_ver_spv(1, 4);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[hdr-mesh] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, 0, 0, ARG, 5, 0);

	if(!CTX.m_err)
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);

	printf("aclspv_compile: %d\n", (int)RET);
	printf("output spirv: %p, %u\n", (void*)spirv, count);

	if(RET != ACLSPV_COMPILE_OK || !spirv) {
		fprintf(stderr, "[hdr-mesh] compile failed: %d\n", (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[hdr-mesh] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(s_count_op(spirv, count, (unsigned)SpvOpEmitMeshTasksEXT) != 1) {
		fputs("[hdr-mesh] no single OpEmitMeshTasksEXT\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_payload_ok(spirv, count)) {
		fputs("[hdr-mesh] the payload is not the TaskPayloadWorkgroupEXT variable\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	/** the emit is lowered in place, so nothing is called. */
	if(acltest_spirv_count_op(spirv, count,
				ACLTEST_SPV_OP_FUNCTION_CALL) != 0) {
		fputs("[hdr-mesh] the emit was left as a function call\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[hdr-mesh] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
