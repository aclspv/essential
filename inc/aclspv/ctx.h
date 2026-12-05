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

#ifndef aclspv_ctx_h
#define aclspv_ctx_h

#include "./ctx/common.h"
#include "./ctx/diag.h"
#include "./ctx/capability.h"
#include "./ctx/comp.h"
#include "./ctx/dump.h"
#include "./ctx/ext.h"
#include "./ctx/extinst.h"
#include "./ctx/init-fini.h"
#include "./ctx/status.h"
#include "./ctx/sym.h"

#ifdef	aclspv_h
#include "./ctx/ctx.h"
#endif

ae2f_extern ACLSPV_ABI_LINK aclspv_compile_t aclspv_ctx_clear(h_aclspv_ctx_t h_ctx);

#endif
