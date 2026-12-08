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

#include <aclspv/entrypoint.h>
#include <aclspv/int.h>
#include <aclspv/storage_class.h>
#include <aclspv/worksize.h>

typedef struct { i32 m[3][3]; } blk;
_GLCompute
__worksize("#1", "#1", "#1")
void t(
    _StorageBuffer blk* b,
    _StorageBuffer i32 (*p)[3],
    _StorageBuffer i32* io
) {
    i32 a[2][3][4];
    int i, j, k;
    i = io[0];
    j = io[1];
    k = io[2];
    a[i][j][k] = 5;
    a[i][j][k] += 1;
    io[3] = a[1][2][3];
    b->m[i][j] = 7;
    io[4] = b->m[2][i];
    io[5] = p[1][i];
}
