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
void t_switch(
    __attribute__((annotate("aclspv_storage_class(1)"))) i32* in_n,
    __attribute__((annotate("aclspv_storage_class(1)"))) i32* in_k,
    __attribute__((annotate("aclspv_storage_class(3)"))) i32* out_r
) {
    i32 n = *in_n;
    i32 k = *in_k;
    i32 r = 0;
    i32 j = 0;
    switch (k) {
    case 0:
        r = n;
        break;
    case 1:
    case 2:
        r = n + 1;
        break;
    case 3:
        r = n + 2;
    case 4:
        r = r + 3;
        break;
    default:
        r = 0 - 1;
        break;
    }
    switch (n) {
    case 5:
        r = r + 5;
    }
    while (j < n) {
        switch (j) {
        case 6:
            j = j + 1;
            continue;
        case 7:
            break;
        default:
            j = j + 1;
            break;
        }
        j = j + 1;
    }
    r = r + j;
    *out_r = r;
}
