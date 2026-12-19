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

/** @file accel.h
 *
 * the acceleration structure type: `OpTypeAccelerationStructureKHR`.
 *
 * it is an OPAQUE OBJECT with no operands, and the marker `aclspv_accel_struct_khr` on a
 * void-pointer declaration is how c spells it. one such type exists per
 * module, so it is memoised rather than built twice.
 * */

#ifndef	aclutil_cxtp_accel_h
#define	aclutil_cxtp_accel_h

#include "./common.h"

/** the module's `OpTypeAccelerationStructureKHR` id, minted on first use.
 *
 * @return the type id, or 0 on failure (h_ctx->m_err set).
 * */
aclspv_id_t aclty_mk_accel(h_aclspv_ctx_t h_ctx);

#endif
