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

#ifndef	aclcur_ret_h
#define aclcur_ret_h

#include <aclcur.h>
#include <acldef.h>

/** a `return`: the function's terminator, carrying the value it returns.
 *
 * the value arrives already TYPED, and already CAST: the caller evaluates the
 * operand against `aclcur_get_retty` before it gets here (see
 * aclemit/body.c), so this layer has nothing left to check — what it adds is the
 * REFERENCE that keeps the value alive. an op with no other user (the last one
 * of an expression) is dropped by its emitter's refcount gate otherwise. */
aclcur_id_t aclcur_cfg_ret(
		aclspv_vid_t c_val_opt,
		h_aclspv_ctx_t h_ctx
		);

/** SpvOpUnreachable terminator: a structurally emitted block with no live
 * incoming edge must still end with a branch/terminator instruction. */
aclcur_id_t aclcur_cfg_unreachable(h_aclspv_ctx_t h_ctx);

#include "./ret/emit.h"

#endif
