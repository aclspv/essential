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

#ifndef	aclspv_atom_h
#define aclspv_atom_h

#include "./scope/mem.h"

/** @file atom.h
 *
 * the `aclspv_atom_*` builtins, one macro per instruction.
 *
 * they have no definition on purpose: the compiler recognises the call by
 * spelling and emits the instruction in place, so no symbol is ever created
 * and no body is ever looked for.
 *
 * every signature takes the pointer first, then the SCOPE and the
 * MEMORY-SEMANTICS words, then the value(s) — the order the SPIR-V
 * instruction takes them: Pointer, Scope, Memory Semantics,
 * [Unequal Memory Semantics,] Value(s). the two words are INTEGER CONSTANTS,
 * not runtime operands.
 *
 * every declaration is OVERLOADABLE, so `(T, post)` names one concrete shape:
 * `T` is the pointee, and `post` is pasted onto the name. a plain call needs
 * no suffix (`aclspv_atom_add(p, s, m, v)`), because the compiler picks the
 * instruction from the pointee; the suffix is for a shader that declares two
 * shapes of the same type name side by side.
 * @{
 * */

/** OpAtomicLoad: `p` := the word at `p`. */
#define __aclspv_atom_load(T, post)	\
	T aclspv_atom_load##post(T* p, _Scope_t, _MemorySementicsMask_t)	\
__attribute__((overloadable))

/** OpAtomicStore: put `v` at `p`. */
#define __aclspv_atom_store(T, post)	\
	void aclspv_atom_store##post(T* p, _Scope_t, _MemorySementicsMask_t, T v)	\
__attribute__((overloadable))

/** OpAtomicExchange: swap `v` in, yielding what was there. */
#define __aclspv_atom_exchange(T, post)	\
	T aclspv_atom_exchange##post(T* p, _Scope_t, _MemorySementicsMask_t, T v)	\
__attribute__((overloadable))

/** OpAtomicCompareExchange: store `v` only when `comparator` matches.
 *
 * the only shape with TWO semantics words: the equal one first, the unequal
 * one second. */
#define __aclspv_atom_compare_exchange(T, post)	\
	T aclspv_atom_compare_exchange##post(T* p, _Scope_t	\
			, _MemorySementicsMask_t, _MemorySementicsMask_t	\
			, T v, T comparator)	\
__attribute__((overloadable))

/** OpAtomicIIncrement: `p` += 1, yielding what was there. */
#define __aclspv_atom_increment(T, post)	\
	T aclspv_atom_increment##post(T* p, _Scope_t, _MemorySementicsMask_t)	\
__attribute__((overloadable))

/** OpAtomicIDecrement: `p` -= 1, yielding what was there. */
#define __aclspv_atom_decrement(T, post)	\
	T aclspv_atom_decrement##post(T* p, _Scope_t, _MemorySementicsMask_t)	\
__attribute__((overloadable))

/** OpAtomicIAdd, or OpAtomicFAddEXT for a floating-point pointee. */
#define __aclspv_atom_add(T, post)	\
	T aclspv_atom_add##post(T* p, _Scope_t, _MemorySementicsMask_t, T v)	\
__attribute__((overloadable))

/** OpAtomicISub. */
#define __aclspv_atom_sub(T, post)	\
	T aclspv_atom_sub##post(T* p, _Scope_t, _MemorySementicsMask_t, T v)	\
__attribute__((overloadable))

/** OpAtomicSMin / OpAtomicUMin, or OpAtomicFMinEXT for a floating-point
 * pointee: the signed form follows the pointee's signedness. */
#define __aclspv_atom_min(T, post)	\
	T aclspv_atom_min##post(T* p, _Scope_t, _MemorySementicsMask_t, T v)	\
__attribute__((overloadable))

/** OpAtomicSMax / OpAtomicUMax, or OpAtomicFMaxEXT for a floating-point
 * pointee. */
#define __aclspv_atom_max(T, post)	\
	T aclspv_atom_max##post(T* p, _Scope_t, _MemorySementicsMask_t, T v)	\
__attribute__((overloadable))

/** OpAtomicAnd. */
#define __aclspv_atom_and(T, post)	\
	T aclspv_atom_and##post(T* p, _Scope_t, _MemorySementicsMask_t, T v)	\
__attribute__((overloadable))

/** OpAtomicOr. */
#define __aclspv_atom_or(T, post)	\
	T aclspv_atom_or##post(T* p, _Scope_t, _MemorySementicsMask_t, T v)	\
__attribute__((overloadable))

/** OpAtomicXor. */
#define __aclspv_atom_xor(T, post)	\
	T aclspv_atom_xor##post(T* p, _Scope_t, _MemorySementicsMask_t, T v)	\
__attribute__((overloadable))

/** @} */

#endif
