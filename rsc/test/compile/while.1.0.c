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
void t_while(
    __attribute__((annotate("aclspv_storage_class(1)"))) i32* in_n,
    __attribute__((annotate("aclspv_storage_class(3)"))) i32* out_sum
) {
    i32 i = 0;
    i32 sum = 0;
    i32 a = 0;
    while (i < *in_n) {
        i = i + 1;
        if (i == 3) { continue; }
        if (i == 7) { break; }
        sum = sum + i;
    }
    while (a < 2) {
        i32 b = 0;
        while (b < 2) {
            sum = sum + a + b;
            b = b + 1;
        }
        a = a + 1;
    }
    *out_sum = sum + a;
}
