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
#ifndef	aclspv_barrier_h
#define aclspv_barrier_h

#include "./scope/mem.h"

/**
 * @name synchronisation builtins
 *
 * they have no definition on purpose: the compiler recognises the call by
 * spelling and emits the instruction in place, so no symbol is ever created
 * and no body is ever looked for.
 *
 * the arguments are scope / memory-semantics words, not expressions: each one
 * must be an integer constant expression, and its numbering belongs to the
 * memory model the context declares (GLSL450 uses `SpvScope*` and
 * `SpvMemorySemantics*Mask`; Vulkan uses `SpvScope*KHR`).
 *
 * both return void: a barrier is a statement, not a value.
 * @{
 * */

/** OpControlBarrier: synchronise the execution and memory domains.
 *
 * @param scope_exec	SpvScope_: who has to reach this point
 * @param scope_mem	SpvScope_: the memory any following control-dependent
 *			access observes under the semantics below
 * @param mem_sem	SpvMemorySemanticsMask: which memories and which
 *			flavours of ordering
 * */
void aclspv_ctlbar(_Scope_t scope_exec, _Scope_t scope_mem, _MemorySementicsMask_t mem_sem);

/** OpMemoryBarrier: order this invocation's memory accesses against every
 * memory access in `scope_mem`.
 * */
void aclspv_membar(_Scope_t scope_mem, _MemorySementicsMask_t mem_sem);

/** @} */

#endif
