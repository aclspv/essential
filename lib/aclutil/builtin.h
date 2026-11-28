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

#ifndef	aclutil_builtin_h
#define	aclutil_builtin_h

#include <aclspv.h>
#include <string.h>

/** 1 when the name is one of THIS project's builtins.
 *
 * every `aclspv_`-prefixed name is reserved: a call to one is lowered in
 * place, so a declaration of it is a SIGNATURE for the user's types and never
 * an external function — it is not a call target and not an import. a call to
 * one that no lane lowers is an error, not a link.
 * */
ae2f_inline_f ae2f_ccconst static aclspv_bool_t aclutil_is_aclspv_builtin(
		const char* ae2f_restrict	c_name
		) {
	return (aclspv_bool_t)(c_name && !strncmp(c_name, "aclspv_", 7));
}

/** 1 when the name is one of CLANG's builtins.
 *
 * the `__builtin_` prefix belongs to the frontend, not to this project: the
 * compiler only recognises the ones it lowers, and the rest are clang's own.
 * */
ae2f_inline_f ae2f_ccconst static aclspv_bool_t aclutil_is_builtin_name(
		const char* ae2f_restrict	c_name
		) {
	return (aclspv_bool_t)(c_name && !strncmp(c_name, "__builtin_", 10));
}

/** 1 when the name is one the compiler reserves: this project's own `aclspv_`
 * prefix, or clang's `__builtin_` one.
 *
 * both are lowered rather than defined, so neither may carry a body — a
 * definition under either prefix would compete with the lowering.
 * */
ae2f_inline_f ae2f_ccconst static aclspv_bool_t aclutil_is_builtin_reserved(
		const char* ae2f_restrict	c_name
		) {
	return (aclspv_bool_t)(	aclutil_is_aclspv_builtin(c_name)
			|| aclutil_is_builtin_name(c_name));
}

/** 1 when the name spells `c_builtin`, possibly with a suffix.
 *
 * a SUFFIX is a c-overloading workaround, and it exists only for THIS project's
 * names: c cannot select a signature by its result type, so one lowering takes
 * several spellings — `aclspv_mat_coopload_a` and `aclspv_mat_coopload_acc` are
 * the same lane for two matrix kinds.
 *
 * clang's `__builtin_` names carry no such convention, and must never be
 * reached by accident: those are matched EXACTLY, so only an `aclspv_` builtin
 * tolerates a suffix.
 * */
ae2f_inline_f ae2f_ccconst static aclspv_bool_t aclutil_is_builtin_prefixed(
		const char* ae2f_restrict	c_name,
		const char* ae2f_restrict	c_builtin
		) {
	size_t L;

	if(!c_name || !c_builtin)
		return 0;

	/** only this project's prefix may carry a suffix. */
	if(strncmp(c_builtin, "aclspv_", 7))
		return (aclspv_bool_t)(!strcmp(c_name, c_builtin));

	L = strlen(c_builtin);

	if(strncmp(c_name, c_builtin, L))
		return 0;

	return 1;
}

#endif
