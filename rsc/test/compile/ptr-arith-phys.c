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
__attribute__((annotate("aclspv_wrkgroup_size(1,1,1)")))
void t(__attribute__((annotate("aclspv_storage_class(12)"))) i32* io) {
    i32 a[4];
    i32* q;
    i32* r;
    int i;
    i = io[0];
    a[0] = 1; a[1] = 2; a[2] = 3;
    q = &a[0];
    io[1] = *(q + 1);
    io[2] = *(1 + q);
    io[3] = *(q + i);
    io[4] = *(q + 2 - 1);
    q += 1;
    io[5] = q[0];
    q -= 1;
    ++q;
    --q;
    r = &a[2];
    io[6] = r - q;
    io[7] = (q == r);
    io[8] = (q != r);
    io[9] = (q < r);
    io[10] = (q >= r);
    io[11] = (q != 0);
    io[12] = (q == 0);
    io[13] = (0 != q);
}
