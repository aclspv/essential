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
 *
 * See the LICENSE file for the full text, including LLVM Exceptions.
 */

#ifndef	aclspv_deriv_h
#define aclspv_deriv_h

/** @file deriv.h
 *
 * the screen-space derivative builtins. each is a CORE instruction — `OpDPdx`,
 * `OpDPdy`, `OpFwidth` and their `Fine` / `Coarse` forms — so the carve emits
 * the plain instruction and imports no extension.
 *
 * they HAVE NO DEFINITION on purpose, exactly like the atomics: the compiler
 * recognises the call by spelling and emits the instruction in place, so no
 * symbol is created and no body is looked for. `__builtin_spirv_fwidth` is
 * clang's own name for the plain form; the rest are this project's `aclspv_`
 * builtins, which the user declares for the shape it calls.
 *
 * a derivative is valid only in a FRAGMENT stage: `spirv-val` rejects a
 * derivative instruction under any other execution model.
 *
 * every declaration is OVERLOADABLE, so `(T, post)` names one concrete shape:
 * `T` is the value type (a scalar or a vector), and `post` is pasted onto the
 * name. a plain call needs no suffix (`aclspv_fwidth_fine(x)`); the suffix is
 * for a shader that declares two shapes of the same name side by side.
 * @{
 * */

/** OpDPdx: partial derivative in the window x. */
#define __aclspv_ddx(T, post)	\
	T aclspv_ddx##post(T x) __attribute__((overloadable))

/** OpDPdy: partial derivative in the window y. */
#define __aclspv_ddy(T, post)	\
	T aclspv_ddy##post(T x) __attribute__((overloadable))

/** OpDPdxFine: `OpDPdx` computed as fine as the implementation allows. */
#define __aclspv_ddx_fine(T, post)	\
	T aclspv_ddx_fine##post(T x) __attribute__((overloadable))

/** OpDPdyFine: `OpDPdy` computed as fine as the implementation allows. */
#define __aclspv_ddy_fine(T, post)	\
	T aclspv_ddy_fine##post(T x) __attribute__((overloadable))

/** OpFwidthFine: `OpFwidth` computed as fine as the implementation allows. */
#define __aclspv_fwidth_fine(T, post)	\
	T aclspv_fwidth_fine##post(T x) __attribute__((overloadable))

/** OpDPdxCoarse: `OpDPdx` computed on a coarse (quad) basis. */
#define __aclspv_ddx_coarse(T, post)	\
	T aclspv_ddx_coarse##post(T x) __attribute__((overloadable))

/** OpDPdyCoarse: `OpDPdy` computed on a coarse (quad) basis. */
#define __aclspv_ddy_coarse(T, post)	\
	T aclspv_ddy_coarse##post(T x) __attribute__((overloadable))

/** OpFwidthCoarse: `OpFwidth` computed on a coarse (quad) basis. */
#define __aclspv_fwidth_coarse(T, post)	\
	T aclspv_fwidth_coarse##post(T x) __attribute__((overloadable))

/** @} */

#endif
