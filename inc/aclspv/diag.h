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

#ifndef	aclspv_diag_h
#define aclspv_diag_h

#include "./diag/ctx.h"
#include "./ctx.h"
#include "./bool.h"
#include "./link.h"

#include <ae2f/cc/fnpretty.h>

ACLSPV_ABI_LINK aclspv_bool_t aclspv_diag_init(h_aclspv_diag_t init, h_aclspv_ctx_t h);
ACLSPV_ABI_LINK void aclspv_diag_fini(h_aclspv_diag_t fini_opt);

ACLSPV_ABI_LINK void aclspv_diag_free(h_aclspv_diag_t dispose_opt);

ACLSPV_ABI_LINK ae2f_retnew1(aclspv_diag_free) x_aclspv_diag* aclspv_diag_make(h_aclspv_ctx_t h);

#endif
