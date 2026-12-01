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

#ifndef	aclcfg_ocl_h
#define	aclcfg_ocl_h

#include <aclspv.h>

/** true when the context targets OpenCL `c_mjr.c_mnr` or later.
 *
 * the version encoding puts the major field above the minor field, so the
 * encoded words compare numerically. */
ae2f_inline_f static aclspv_bool_t aclcfg_ocl_at_least(
		const h_aclspv_ctx_t	h_ctx,
		const aclspv_wrd_t	c_mjr,
		const aclspv_wrd_t	c_mnr
		) {
	return (aclspv_bool_t)(
			h_ctx
			&& h_ctx->m_usrcfg.m_ver_ocl
				>= aclspv_ver_ocl2(c_mjr, c_mnr));
}

#endif
