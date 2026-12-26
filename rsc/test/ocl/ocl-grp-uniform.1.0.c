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
typedef _Bool b32;
b32 aclspv_grp_all(u32, b32);
u32 aclspv_grp_iadd(u32, u32, u32);
_Kernel
__worksize("#1", "#1", "#1")
void k(_CrossWorkgroup u32 *out) {
	u32 v = out[0];
	b32 a = aclspv_grp_all(2, v != 0);
	u32 s = aclspv_grp_iadd(2, 0, v);
	out[0] = (u32)a + s;
}
