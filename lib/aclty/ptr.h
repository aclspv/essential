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

#ifndef	util_cxtp_ptr_h
#define	util_cxtp_ptr_h

#include "./common.h"

aclspv_id_t aclty_mk_ptr(
		const aclspv_id_t	c_type_elm,
		const SpvStorageClass	c_storage_class,
		const h_aclspv_ctx_t	h_ctx
		);

/** the module's `OpTypeUntypedPointerKHR` id for one storage class. */
aclspv_id_t aclty_mk_untyped_ptr(
		const SpvStorageClass	c_storage_class,
		CXCursor		c_cur,
		const h_aclspv_ctx_t	h_ctx
		);

#endif
