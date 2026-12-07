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

/** qcom-no-flag
 *
 * the QCOM lane is gated twice. `ACLSPV_SUPPORT_QCOM=1` makes the builtin exist;
 * `ACLSPV_CTX_FLAG0_VENDOR_QCOM` is what lets THIS context use it. the caller
 * declares the extension and the capability here, and the call is still refused:
 * the context did not opt into the lane.
 * */

int main(void) {
	const char*		ARG[] = {__ACLSPV_RSC_DIR "/test/comp-qcom-noflag/qcom-no-flag.1.0.c", ACLTEST_DEV_INC, ACLTEST_BUILD_INC};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	aclspv_compile_t	RET;

	/** deliberately NO `ACLSPV_CTX_FLAG0_VENDOR_QCOM`: the lane is built into
	 * this compiler, and this context still may not use it. */
	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0 = ACLSPV_CTX_FLAG0_SYMBOL;
	usrcfg.m_mdl_mem = SpvMemoryModelGLSL450;

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[qcom-no-flag] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	if(!aclspv_add_extension_from_ctx(&CTX, "SPV_QCOM_image_processing")
			|| !aclspv_add_capability_from_ctx(
				&CTX, SpvCapabilityTextureBoxFilterQCOM)) {
		fputs("[qcom-no-flag] vendor declaration failed\n", stderr);
		aclspv_fini_ctx(&CTX);
		return EXIT_FAILURE;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, 0, 0, ARG, 5, 0);

	if(!CTX.m_err)
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);
	free(spirv);

	printf("aclspv_compile: %d\n", (int)RET);

	if(!RET) {
		fputs("[qcom-no-flag] a QCOM instruction was emitted without "
				"ACLSPV_CTX_FLAG0_VENDOR_QCOM\n", stderr);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
