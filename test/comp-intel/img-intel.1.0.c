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

/** untyped pointer access chain + atomic:
 *
 *   aclspv_untyped_access_chain(base, index)
 *
 * the base carries a single-member carrier type; the access chain records the
 * selected data type, and the atomic lane recovers the pointee from it.
 * */

static aclspv_bool_t s_vk_check(
		const char* ae2f_restrict c_name,
		ae2f_unused aclspv_bool_t c_require_enabled,
		ae2f_unused aclspv_usrcfg_vkext_client_t c_client
		) {
	(void)c_name;
	(void)c_require_enabled;
	(void)c_client;
	return 0;
}

static aclspv_bool_t s_vk_tryadd(
		const char* ae2f_restrict c_name,
		ae2f_unused aclspv_bool_t c_require_enabled,
		ae2f_unused aclspv_usrcfg_vkext_client_t c_client
		) {
	(void)c_name;
	(void)c_require_enabled;
	(void)c_client;
	return 0;
}

int main(void) {
	const char*		ARG[] = {__ACLSPV_RSC_DIR "/test/comp-intel/img-intel.1.0.c", ACLTEST_DEV_INC, ACLTEST_BUILD_INC};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	acltest_spirv_stats	stats;
	aclspv_compile_t	RET;

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0 = (ACLSPV_CTX_FLAG0_SYMBOL | ACLSPV_CTX_FLAG0_VENDOR_INTEL);
	usrcfg.m_mdl_mem = SpvMemoryModelGLSL450;
	usrcfg.m_vk_ext_req_check = s_vk_check;
	usrcfg.m_vk_ext_req_tryadd = s_vk_tryadd;

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[img-intel] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	if(!aclspv_add_extension_from_ctx(&CTX, "SPV_INTEL_bindless_images")
			|| !aclspv_add_extension_from_ctx(&CTX, "SPV_INTEL_subgroups")
			|| !aclspv_add_extension_from_ctx(&CTX, "SPV_INTEL_media_block_io")
			|| !aclspv_add_capability_from_ctx(&CTX, SpvCapabilityBindlessImagesINTEL)
			|| !aclspv_add_capability_from_ctx(&CTX, SpvCapabilitySubgroupImageBlockIOINTEL)
			|| !aclspv_add_capability_from_ctx(&CTX, SpvCapabilitySubgroupImageMediaBlockIOINTEL)) {
		fputs("[img-intel] vendor declaration failed\n", stderr);
		aclspv_fini_ctx(&CTX);
		return EXIT_FAILURE;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, 0, 0, ARG, 5, 0);

	if(!CTX.m_err)
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);

	printf("aclspv_compile: %d\n", (int)RET);
	printf("output spirv: %p, %u\n", (void*)spirv, count);

	if(RET != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[img-intel] compile failed: %d\n", (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!spirv || acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[img-intel] invalid spir-v output\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		const unsigned c_himg = acltest_spirv_count_op(
				spirv, count, 6529);
		const unsigned c_hsmp = acltest_spirv_count_op(
				spirv, count, 6530);
		const unsigned c_hsi = acltest_spirv_count_op(
				spirv, count, 6531);
		const unsigned c_blk = acltest_spirv_count_op(
				spirv, count, 5577);
		const unsigned c_blkw = acltest_spirv_count_op(
				spirv, count, 5578);
		const unsigned c_media = acltest_spirv_count_op(
				spirv, count, 5580);
		const unsigned c_mediaw = acltest_spirv_count_op(
				spirv, count, 5581);

		printf("img-intel: himg=%u hsmp=%u hsi=%u blk=%u blkw=%u media=%u mediaw=%u\n",
				c_himg, c_hsmp, c_hsi, c_blk, c_blkw, c_media, c_mediaw);

		if(c_himg != 1 || c_hsmp != 1 || c_hsi != 1
				|| c_blk != 1 || c_blkw != 1
				|| c_media != 1 || c_mediaw != 1) {
			fputs("[img-intel] an INTEL image instruction is missing\n", stderr);
			free(spirv);
			return EXIT_FAILURE;
		}
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[img-intel] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
