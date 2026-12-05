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

#ifndef	aclspv_scan_gets_cc
#define aclspv_scan_gets_cc

#include <ae2f/pat/macrofunc.h>
#include <aclscan/common.h>
#include <aclmem.h>

#include <stddef.h>

ae2f_MAC() aclscan_str_in_gets(aclspv_bool_t& c_rc, char (c_out)[], const size_t c_n, aclscan_str_in& c_h) {
	size_t n = (size_t)c_n;

	ae2f_ifneznrm_strict(!(c_rc)) {
		ae2f_ifnezerr_strict(!(c_h).m_p) {
			(c_rc) = 1;
		} else {
			ae2f_ifnezerr_strict(n
					&& ((c_h).m_off > (c_h).m_num
						|| n > (c_h).m_num - (c_h).m_off)) {
				(c_rc) = 1;
			} else {
				aclmemcpy((c_out), (c_h).m_p + (c_h).m_off, (aclspv_wrd_t)n);
			}
		}
	}
}

#endif
