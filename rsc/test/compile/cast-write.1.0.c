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

typedef int i32;
struct S { i32 c; };
__attribute__((annotate("aclspv_execmodel(5)")))
__attribute__((annotate("aclspv_wrkgroup_size(1,1,1)")))
void t_cast_write(
    __attribute__((annotate("aclspv_storage_class(1)"))) i32* in,
    __attribute__((annotate("aclspv_storage_class(12)"))) struct S* p,
    __attribute__((annotate("aclspv_storage_class(3)"))) i32* out
) {
    _Bool r = *in != 0;
    i32 a[2];
    a[0] = r;
    p->c = r;
    struct S s;
    s.c = r;
    *out = a[0] + p->c + s.c;
}
