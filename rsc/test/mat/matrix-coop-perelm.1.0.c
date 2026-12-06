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
typedef int i32;
typedef f32 f32x4 __attribute__((ext_vector_type(4)));
typedef __attribute__((annotate("aclspv_mat_coop(#3, #2)")))
    struct { f32x4 c[4]; } coop_acc;
coop_acc aclspv_coopload_acc(const f32* p) __attribute__((overloadable));
void aclspv_coopstore_acc(f32* p, coop_acc m) __attribute__((overloadable));
coop_acc aclspv_mat_coop_perelm(coop_acc m, f32 (*f)(i32, i32, f32))
    __attribute__((overloadable));
coop_acc aclspv_mat_coop_perelm(coop_acc m, f32 (*f)(i32, i32, f32, f32), f32 w)
    __attribute__((overloadable));
f32 weight(i32 row, i32 col, f32 v);
f32 scaled(i32 row, i32 col, f32 v, f32 w);
__attribute__((annotate("aclspv_execmodel(5)")))
__attribute__((annotate("aclspv_wrkgroup_size(1,1,1)")))
void t(
    __attribute__((annotate("aclspv_storage_class(12)"))) f32* in,
    __attribute__((annotate("aclspv_storage_class(12)"))) f32* out
) {
    coop_acc m;
    coop_acc r;
    m = aclspv_coopload_acc(in);
    r = aclspv_mat_coop_perelm(m, weight);
    aclspv_coopstore_acc(out, r);
    r = aclspv_mat_coop_perelm(m, scaled, in[1]);
    aclspv_coopstore_acc(out, r);
}
f32 weight(i32 row, i32 col, f32 v) { return v + (f32)(row + col); }
f32 scaled(i32 row, i32 col, f32 v, f32 w) { return v * w; }
