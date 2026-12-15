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
 * See the License for the full text, including LLVM Exceptions.
 */

/** @file event.h
 *
 * the event type: `OpTypeEvent`.
 *
 * an event is an OPAQUE OBJECT with no operands, and the marker `aclspv_event`
 * on a void-pointer declaration is how c spells it. one such type exists per
 * module, so it is memoised rather than built twice.
 * */

#ifndef	aclutil_cxtp_event_h
#define	aclutil_cxtp_event_h

#include "./common.h"

/** the module's `OpTypeEvent` id, minted on first use.
 *
 * @return the type id, or 0 on failure (h_ctx->m_err set).
 * */
aclspv_id_t aclty_mk_event(h_aclspv_ctx_t h_ctx);

#endif
