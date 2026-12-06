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

#ifndef	acltest_onefile_h
#define acltest_onefile_h

/** path the test writes its SPIR-V module to.
 *
 * the build passes -DACLTEST_OUT="<path>" per test target (see
 * cmake/test.cmake); the fallback keeps a standalone invocation writing
 * into its working directory.
 * */
#ifndef ACLTEST_OUT
#define ACLTEST_OUT "result.spv"
#endif

#include <ae2f/cc/inline.h>
#include <string.h>

/** concatenate short literals into `rd_dst`.
 *
 * strict C90 only guarantees 509 characters per string literal, so shader
 * sources longer than that are assembled from an array of shorter lines at
 * runtime instead of one oversized literal.
 * */
ae2f_inline_f static void acltest_concat(
		char* ae2f_restrict	rd_dst,
		const char* const*	rd_lines,
		unsigned		c_num
		) {
	unsigned i;
	rd_dst[0] = '\0';
	for(i = 0; i < c_num; ++i)
		strcat(rd_dst, rd_lines[i]);
}

#endif
