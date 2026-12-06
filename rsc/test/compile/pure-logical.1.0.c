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
void t_pure_logical(
    __attribute__((annotate("aclspv_storage_class(1)"))) i32* a,
    __attribute__((annotate("aclspv_storage_class(1)"))) i32* b,
    __attribute__((annotate("aclspv_storage_class(3)"))) i32* out
) {
    _Bool ba = *a;
    _Bool bb = *b;
    i32 x = ba && bb;
    i32 y = ba || bb;
    i32 z = 1 && 2;
    i32 w = 1 || 0;
    *out = x + y + z + w;
}
