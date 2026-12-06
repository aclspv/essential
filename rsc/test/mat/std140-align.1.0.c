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
typedef float f32x2 __attribute__((ext_vector_type(2)));
typedef struct { f32 a; f32x2 b; } block140_t;
typedef struct { f32 x; f32 a; f32x2 b; } block430_t;
__attribute__((annotate("aclspv_execmodel(5)")))
__attribute__((annotate("aclspv_wrkgroup_size(1,1,1)")))
void t(
    __attribute__((annotate("aclspv_layout(1)")))
    __attribute__((annotate("aclspv_storage_class(12)"))) block140_t* u140,
    __attribute__((annotate("aclspv_storage_class(12)"))) block430_t* u430,
    __attribute__((annotate("aclspv_storage_class(3)"))) f32x2* o
) {
    *o = u140->b + u430->b;
}
