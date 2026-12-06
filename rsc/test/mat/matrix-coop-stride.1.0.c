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

typedef float f32;
typedef f32 f32x4 __attribute__((ext_vector_type(4)));
typedef __attribute__((annotate("aclspv_mat_coop(#3, #0)")))
    __attribute__((annotate("aclspv_rowmgr")))
    struct { f32x4 c[4]; } coop_row;
coop_row aclspv_coopload(const f32* p) __attribute__((overloadable));
coop_row aclspv_coopload(const f32* p, unsigned stride) __attribute__((overloadable));
void aclspv_coopstore(f32* p, coop_row m) __attribute__((overloadable));
void aclspv_coopstore(f32* p, coop_row m, unsigned stride) __attribute__((overloadable));
__attribute__((annotate("aclspv_execmodel(5)")))
__attribute__((annotate("aclspv_wrkgroup_size(1,1,1)")))
void t(
    __attribute__((annotate("aclspv_storage_class(12)"))) f32* in,
    __attribute__((annotate("aclspv_storage_class(12)"))) f32* out
) {
    coop_row m;
    coop_row n;
    m = aclspv_coopload(in);
    aclspv_coopstore(out, m);
    n = aclspv_coopload(in, 32u);
    aclspv_coopstore(out, n, 64u);
}
