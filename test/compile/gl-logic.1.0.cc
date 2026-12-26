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

#include <aclspv.hh>
#include <assert.h>
#include <fstream>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <ae2f/cc/branches/naive.h>
#include <ae2f/Keys.h>

#include <acltest/srcdir.h>

#if	0
#include <acltest/compile.h>
#endif

#if 1
int main(void);
int main(void) {
	/* the source includes <aclspv-dev/...>, so the device headers are on the
	 * libclang include path here too. */
	const char *ARG[] = {
		__ACLSPV_RSC_DIR "/test/compile/gl-simple.c",
		"-I", __ACLSPV_RSC_DIR "/inc",
		"-I", __ACLSPV_BUILD_DIR "/3rdinc"
	};
	aclspv_compile_t RET;

	aclspv::ctx CTX(aclspv::usrcfg_t()
			.flag0(
				ACLSPV_CTX_FLAG0_SYMBOL
				| ACLSPV_CTX_FLAG0_DUMP_DIAGNOSTICS
			      )
			.mdl_addr(SpvAddressingModelLogical)
			.mdl_mem(SpvMemoryModelGLSL450)
			.spirv_ver(1, 0)
			);

	aclspv_wrd_t *spirv0;
	aclspv_wrdcount_t spirv_count;

	printf("flag0: %u\n", static_cast<unsigned>(CTX.me().m_usrcfg.m_flag0));

	RET = CTX.build3(NULL, 0, ARG, 3, 0);
	ae2f_ifnezerr(RET) {
		printf("[err] aclspv_compile:	%d\n", static_cast<int>(RET));
		return static_cast<int>(RET);
	}

	RET = CTX.dump_output(spirv_count, spirv0);
	ae2f_ifnezerr(RET) {
		printf("[err] dump_output:	%d\n", static_cast<int>(RET));
		return static_cast<int>(RET);
	}

	printf("output spirv: %p, %u\n", reinterpret_cast<void *>(spirv0),
			spirv_count);

	if(!spirv0) return EXIT_FAILURE;
	if (spirv0) {
		std::ofstream ofs(ACLTEST_OUT, std::ios::binary);
		unless(ofs.is_open()) goto FPOPEN_FAILED;
		ofs.write(reinterpret_cast<char *>(spirv0),
				static_cast<std::streamsize>(
					static_cast<size_t>(spirv_count) *
					sizeof(aclspv::wrd_t)));
		ofs.close();

FPOPEN_FAILED:;
	}

	puts("freeing spirv");
	free(spirv0);

	return static_cast<int>(CTX.me().m_err);
}
#else

#endif
