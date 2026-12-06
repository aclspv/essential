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
#include <acltest/srcdir.h>
#include <acltest/compile.h>
#include <acltest/spirv.h>
#include <ae2f/Keys.h>


static int s_run(aclspv_wrd_t c_flag, unsigned c_want_call)
{

	aclspv_compile_t RET;
	aclspv_wrd_t* spirv = 0;
	aclspv_wrdcount_t count = 0;
	unsigned calls;
	acltest_spirv_stats stats;
	RET = dbg_aclspv_compile_src(__ACLSPV_RSC_DIR "/test/compile/inline-default.c", &count, &spirv, 0, c_flag);
	if(RET != ACLSPV_COMPILE_OK || !spirv) { fprintf(stderr, "compile failed %d\n", (int)RET); free(spirv); return 1; }
	if(acltest_spirv_scan(spirv, count, &stats)) { fputs("bad spir-v\n", stderr); free(spirv); return 1; }
	calls = acltest_spirv_count_op(spirv, count, (unsigned)SpvOpFunctionCall);
	printf("flag=%u calls=%u\n", (unsigned)c_flag, calls);
	if(calls != c_want_call) { fputs("unexpected OpFunctionCall count\n", stderr); free(spirv); return 1; }
	{ FILE* fp = fopen(ACLTEST_OUT, "wb"); if(fp) { fwrite(spirv, sizeof(*spirv), (size_t)count, fp); fclose(fp); } }
	free(spirv);
	return 0;
}

int main(void)
{
	if(s_run(0, 2)) return EXIT_FAILURE;
	if(s_run(ACLSPV_CTX_FLAG0_INLINE_BY_DEFAULT, 1)) return EXIT_FAILURE;
	return EXIT_SUCCESS;
}
