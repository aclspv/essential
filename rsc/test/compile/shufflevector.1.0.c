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
#include <aclspv/flt.h>
#include <aclspv/storage_class.h>
#include <aclspv/vec.h>
#include <aclspv/worksize.h>

typedef f32 __attribute__((ext_vector_type(4))) f32x4;
typedef f32 __attribute__((ext_vector_type(2))) f32x2;

_GLCompute
__worksize("#1", "#1", "#1")
void t(
    _Input f32x4* a,
    _Input f32x4* b,
    _Output f32x4* out4,
    _Output f32x2* out2
) {
    *out4 = __builtin_shufflevector(*a, *b, 0, 5, 2, 7);
    *out4 = __builtin_shufflevector(__builtin_shufflevector(*a, *b, 0, 5, 2, 7), *a, 1, 6, 2, 0);
    *out4 = __builtin_shufflevector(*a, *b, 0, 5, 2, 7) + *a;
    *out2 = __builtin_shufflevector(*a, *b, 1, 6);
}
