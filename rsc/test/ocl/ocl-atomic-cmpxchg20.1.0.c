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

#include <aclspv-dev/entrypoint.h>
#include <aclspv-dev/int.h>
#include <aclspv-dev/storage_class.h>
#include <aclspv-dev/worksize.h>

#define AC(a) __attribute__((annotate(a)))
u32 aclspv_atom_compare_exchange(u32*, u32, u32, u32, u32, u32) __attribute__((overloadable));
_Kernel
__worksize("#1", "#1", "#1")
void k(_CrossWorkgroup u32 *g, _Workgroup u32 *l) {
	*g = aclspv_atom_compare_exchange(g, 2, 264, 258, *g, 1);
	*l = aclspv_atom_compare_exchange(l, 2, 264, 258, 1, 0);
}
