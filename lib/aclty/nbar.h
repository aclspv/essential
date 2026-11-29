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

/** @file nbar.h
 *
 * the named-barrier type: `OpTypeNamedBarrier`.
 *
 * a named barrier is an OPAQUE OBJECT with no operands, and the marker
 * `aclspv_nbar` on a void-pointer declaration is how c spells it. one such type
 * exists per module, so it is memoised rather than built twice.
 * */

#ifndef	aclutil_cxtp_nbar_h
#define	aclutil_cxtp_nbar_h

#include "./common.h"

/** the module's `OpTypeNamedBarrier` id, minted on first use.
 *
 * the type needs `NamedBarrier`, which SPIR-V only has from version 1.1: the
 * module-wide version is the caller's setting, so an older one is refused here
 * rather than emitted into a module a validator rejects.
 *
 * @return the type id, or 0 on failure (h_ctx->m_err set).
 * */
aclspv_id_t aclty_mk_nbar(h_aclspv_ctx_t h_ctx);

#endif
