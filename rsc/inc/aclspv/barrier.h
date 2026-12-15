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

/** the named-barrier object.
 *
 * `OpTypeNamedBarrier` has no C spelling, so it is a `void*` carrier whose
 * MARKER makes the type — the pointer shape is not it, and any other bearer is
 * refused. it is ABSTRACT: zero size, and it never lives in memory.
 *
 * Requirement: a named barrier is Kernel-only in SPIR-V. it is not a shader
 * barrier; `aclspv_ctlbar` is the execution-scope one.
 * */
typedef __attribute__((annotate("aclspv_nbar"))) void* __named_barrier_t;

/** the event object.
 *
 * `OpTypeEvent` has no C spelling, so it is a `void*` carrier whose MARKER
 * makes the type — the pointer shape is not it, and any other bearer is
 * refused. it is ABSTRACT: zero size, and it never lives in memory. it is
 * the result of `aclspv_grp_async_copy` and the operand of
 * `aclspv_grp_wait_events`, a Kernel-only pair.
 * */
typedef __attribute__((annotate("aclspv_event"))) void* __event_t;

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
 * every one of them returns void: a barrier is a statement, not a value.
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

/** OpControlBarrierArriveEXT: the ARRIVE half of a split barrier.
 *
 * `aclspv_ctlbar` broken in two, from `SPV_EXT_split_barrier`: one invocation
 * signals it has reached the point, and `aclspv_ctlbar_wait` later waits for
 * the rest. the split pair is what lets work sit between the two.
 *
 * Requirement: the `SplitBarrierEXT` capability and extension are added on
 * first use unless the caller owns capabilities and extensions itself.
 *
 * @param scope_exec	SpvScope_: who has to reach this point
 * @param scope_mem	SpvScope_: the memory the wait observes
 * @param mem_sem	SpvMemorySemanticsMask: the semantics of that memory
 * */
void aclspv_ctlbar_arrive(_Scope_t scope_exec, _Scope_t scope_mem, _MemorySementicsMask_t mem_sem);

/** OpControlBarrierWaitEXT: the WAIT half of a split barrier.
 *
 * waits for the `aclspv_ctlbar_arrive` with the same scopes and semantics.
 * */
void aclspv_ctlbar_wait(_Scope_t scope_exec, _Scope_t scope_mem, _MemorySementicsMask_t mem_sem);

/** OpMemoryBarrier: order this invocation's memory accesses against every
 * memory access in `scope_mem`.
 * */
void aclspv_membar(_Scope_t scope_mem, _MemorySementicsMask_t mem_sem);

/** OpMemoryNamedBarrier: wait on a NAMED barrier object.
 *
 * @param bar	the barrier, from `aclspv_nbar_init`; the carrier is
 *		`__named_barrier_t`, declared above
 * @param scope_mem	SpvScope_: the memory the wait observes
 * @param mem_sem	SpvMemorySemanticsMask: the semantics of that memory
 * */
void aclspv_nmembar(__named_barrier_t bar, _Scope_t scope_mem, _MemorySementicsMask_t mem_sem);

/** @} */

#endif
