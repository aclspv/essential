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

#ifndef	aclspv_test_diag_common_h
#define aclspv_test_diag_common_h

#include <aclspv.h>
#include <aclspv/diag.h>

#include <stdio.h>
#include <string.h>

#define	CHECK(c)	do { \
	if(!(c)) { \
		fprintf(stderr, "check failed: %s:%d\n", __FILE__, __LINE__); \
		return 1; \
	} \
} while(0)

ae2f_unused static int s_view_eq(
		aclspv_diag_strview_t v,
		const char* rd,
		aclspv_wrd_t c_num
		) {
	return v.m_p
		&& v.m_sz == c_num
		&& !memcmp(v.m_p, rd, (size_t)c_num);
}

ae2f_unused static aclspv_diag_pathidx_t s_diag_pushpath(
		x_aclspv_diag* d,
		const char* rd,
		aclspv_wrd_t c
		) {
	aclspv_diag_strview_t v;

	v.m_sz = c;
	v.m_p = rd;

	return aclspv_diag_pushpath(d, v);
}

#endif
