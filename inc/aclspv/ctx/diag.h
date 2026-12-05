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

#ifndef	aclspv_ctx_diag_h
#define aclspv_ctx_diag_h

#include "./common.h"
#include <aclspv/diag/ctx.h>

#include <ae2f/Cxx/extern.h>
#include <aclspv/link.h>

/** replace the diag context attached to `h_ctx`; returns the previous one.
 * the previous handle is detached from `h_ctx`, and the new one is attached
 * both as the stored handle and as the fatal sink. aborts are recorded
 * automatically; reject/config sites push their own detailed record before
 * raising the status. */
ae2f_extern ACLSPV_ABI_LINK x_aclspv_diag* aclspv_ctx_change_diag(h_aclspv_diag_t h_diag, h_aclspv_ctx_t h_ctx);

/** current diag handle, or 0. */
ae2f_extern ACLSPV_ABI_LINK x_aclspv_diag* aclspv_ctx_get_diag(h_aclspv_ctx_t h_ctx);

#endif
