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

#ifndef	aclscan_common_h
#define aclscan_common_h

#include <acldef.h>
#include <stddef.h>


/** input state over a non-NUL-terminated `const char*` source.
 *
 * `m_off` points at the caller's `rc_inp_off`: the xscanf macros advance that
 * offset, and this adapter only reads at the current position. */
struct aclscan_str_in {
	const char*	m_p;
	size_t		m_num;
	size_t		m_off;
};

struct aclscan_wrd {
	h_aclspv_ctx_t	m_ctx;
	aclspv_wrd_t	m_value;
};

#endif
