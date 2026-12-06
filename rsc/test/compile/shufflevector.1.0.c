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
typedef f32 __attribute__((ext_vector_type(4))) f32x4;
typedef f32 __attribute__((ext_vector_type(2))) f32x2;
__attribute__((annotate("aclspv_execmodel(5)")))
__attribute__((annotate("aclspv_wrkgroup_size(1,1,1)")))
void t(
    __attribute__((annotate("aclspv_storage_class(1)"))) f32x4* a,
    __attribute__((annotate("aclspv_storage_class(1)"))) f32x4* b,
    __attribute__((annotate("aclspv_storage_class(3)"))) f32x4* out4,
    __attribute__((annotate("aclspv_storage_class(3)"))) f32x2* out2
) {
    *out4 = __builtin_shufflevector(*a, *b, 0, 5, 2, 7);
    *out4 = __builtin_shufflevector(__builtin_shufflevector(*a, *b, 0, 5, 2, 7), *a, 1, 6, 2, 0);
    *out4 = __builtin_shufflevector(*a, *b, 0, 5, 2, 7) + *a;
    *out2 = __builtin_shufflevector(*a, *b, 1, 6);
}
