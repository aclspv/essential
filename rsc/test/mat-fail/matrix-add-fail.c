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

typedef float f3 __attribute__((ext_vector_type(3)));
typedef float f4 __attribute__((ext_vector_type(4)));
typedef __attribute__((annotate("aclspv_colmgr")))
    struct { f4 c[4]; } m4;
typedef __attribute__((annotate("aclspv_colmgr")))
    struct { f3 c[3]; } m3;
__attribute__((overloadable)) m4 aclspv_matadd(m4 a, m4 b);
__attribute__((overloadable)) m4 aclspv_matadd(m4 a, m3 b);
__attribute__((annotate("aclspv_execmodel(5)")))
__attribute__((annotate("aclspv_wrkgroup_size(1,1,1)")))
void t(
    __attribute__((annotate("aclspv_storage_class(1)"))) f4* in,
    __attribute__((annotate("aclspv_storage_class(3)"))) f4* out
) {
    m4 x;
    m3 y;
    m4 z;
    x.c[0] = *in;
    y.c[0] = __builtin_convertvector(*in, f3);
    z = aclspv_matadd(x, y);
    *out = z.c[0];
}
