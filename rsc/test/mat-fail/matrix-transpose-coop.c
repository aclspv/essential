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

typedef float f4 __attribute__((ext_vector_type(4)));
typedef float f3 __attribute__((ext_vector_type(3)));
typedef __attribute__((annotate("aclspv_colmgr")))
    struct { f3 c[4]; } m3x4;
typedef __attribute__((annotate("aclspv_colmgr")))
    struct { f4 c[4]; } m4x4;
__attribute__((overloadable)) m4x4 aclspv_mat_transpose(m3x4 m);
__attribute__((annotate("aclspv_execmodel(5)")))
__attribute__((annotate("aclspv_wrkgroup_size(1,1,1)")))
typedef __attribute__((annotate("aclspv_mat_coop(#3, #0)")))
    __attribute__((annotate("aclspv_colmgr")))
    struct { f4 c[4]; } coop_row;
__attribute__((overloadable)) coop_row aclspv_mat_transpose(coop_row m);
void t(
    __attribute__((annotate("aclspv_storage_class(3)"))) f4* out
) {
    coop_row a;
    a = aclspv_mat_transpose(a);
    *out = a.c[0];
}
