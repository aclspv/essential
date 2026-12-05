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

#ifndef	aclspv_ctx_status_h
#define aclspv_ctx_status_h

#include "./common.h"
#include <aclspv/enum/err.h>
#include <aclspv/link.h>
#include <ae2f/Cxx/extern.h>

/** current status of `h_ctx`. PRM_INVAL_NIL when `h_ctx` is null. */
ae2f_extern ACLSPV_ABI_LINK aclspv_compile_t aclspv_ctx_getstatus(
		const x_aclspv_ctx* ae2f_restrict h_ctx
		);

#endif
