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

/** intel-no-flag
 *
 * the Intel lane is gated twice. `ACLSPV_SUPPORT_INTEL=1` makes the builtins
 * exist; the context has to say it may use them with
 * `ACLSPV_CTX_FLAG0_VENDOR_INTEL`. The extension and the capability are declared
 * here, so the refusal can only come from the bit.
 * */

int main(void) {
	const char*		ARG[] = {__ACLSPV_RSC_DIR "/test/comp-intel-noflag/intel-no-flag.1.0.c", ACLTEST_DEV_INC, ACLTEST_BUILD_INC};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	aclspv_compile_t	RET;

	/** deliberately NO `ACLSPV_CTX_FLAG0_VENDOR_INTEL`: the lane is built into
	 * this compiler, and this context still may not use it. */
	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0 = ACLSPV_CTX_FLAG0_SYMBOL;
	usrcfg.m_mdl_mem = SpvMemoryModelGLSL450;

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[intel-no-flag] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	if(!aclspv_add_extension_from_ctx(&CTX, "SPV_INTEL_bindless_images")
			|| !aclspv_add_capability_from_ctx(
				&CTX, SpvCapabilityBindlessImagesINTEL)) {
		fputs("[intel-no-flag] vendor declaration failed\n", stderr);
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
		fputs("[intel-no-flag] an INTEL instruction was emitted without "
				"ACLSPV_CTX_FLAG0_VENDOR_INTEL\n", stderr);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
