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

#include <aclspv/storage_class.h>

typedef unsigned int u32;
typedef int i32;
#define AC(a) __attribute__((annotate(a)))
struct S { u32 a; i32 b; };
i32 divs(i32 a, i32 b) { return a / b; }
u32 divu(u32 a, u32 b) { return a / b; }
u32 second(_CrossWorkgroup u32 *p, u32 i) { return p[i]; }
u32 local(u32 x) {
    u32 a[2];
    u32 *q;
    a[0] = x;
    q = &a[0];
    return q[1u] + a[0];
}
u32 st(struct S s) { return s.a + (u32)s.b; }
