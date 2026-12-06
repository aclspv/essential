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
__attribute__((annotate("aclspv_execmodel(5)")))
__attribute__((annotate("aclspv_wrkgroup_size(1, 1, 1)")))
void t_wg(
    __attribute__((annotate("aclspv_storage_class(4)"))) i32* w_out,
    __attribute__((annotate("aclspv_storage_class(4)"))) i32* w_scratch,
    __attribute__((annotate("aclspv_storage_class(1)"))) i32* in_n,
    __attribute__((annotate("aclspv_storage_class(3)"))) i32* out_v
) {
    i32 t = *in_n;
    w_scratch[0] = t + 1;
    w_out[0] = w_scratch[0] * 2;
    *out_v = w_out[0];
}
