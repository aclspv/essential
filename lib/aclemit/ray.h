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

#ifndef	aclemit_ray_h
#define	aclemit_ray_h

#include <aclspv.h>

/**
 * @file
 * @brief	the ray tracing pipeline builtins, lowered in place.
 *
 *	void aclspv_ignore_intersection(void);	OpIgnoreIntersectionKHR
 *	void aclspv_terminate_ray(void);	OpTerminateRayKHR
 *
 * both are the ANY-HIT stage's terminators: `aclspv_ignore_intersection`
 * continues with the next candidate, `aclspv_terminate_ray` accepts the hit.
 * like the task stage's emit they are terminators, so the body emitter ends
 * the block there and the statements after them start a new, unreachable
 * block (dropped by the termination analysis).
 *
 * neither takes an operand and neither returns a value. both are declared for
 * the `AnyHitKHR` stage only; a call in an entry point that names another
 * model is refused (`RAY_TERMINATE_STAGE_INVAL`).
 *
 * no symbol is created, no body is looked for, and no import is declared even
 * when the source declared a prototype.
 * */

/** true when the call cursor spells one of the ray terminator builtins. */
aclspv_bool_t aclemit_ray_is_term(CXCursor c_cur);

/** true when the call cursor spells a non-terminator ray builtin
 * (`aclspv_trace_ray` / `aclspv_execute_callable`). */
aclspv_bool_t aclemit_ray_is_trace(CXCursor c_cur);

/** lower one trace / execute-callable call statement into the current block.
 *
 * emits `OpTraceRayKHR` or `OpExecuteCallableKHR`. unlike the terminators
 * this is an ordinary statement: the block continues after it.
 *
 * @return 0 on success; nonzero when the call is malformed (h_ctx->m_err set).
 * */
aclspv_bool_t aclemit_ray_trace(CXCursor c_cur, h_aclspv_ctx_t h_ctx);

/** lower one terminator call statement into the current block.
 *
 * emits `OpIgnoreIntersectionKHR` or `OpTerminateRayKHR` (no operands, no
 * result). the CALLER owns the terminator state: the block is not ended by
 * this function, `aclemit_body` sets the no-fall-through flag and opens the
 * next label, the way a `return` does.
 *
 * @return 0 on success; nonzero when the call is malformed (h_ctx->m_err set).
 * */
aclspv_bool_t aclemit_ray_term(CXCursor c_cur, h_aclspv_ctx_t h_ctx);

#endif
