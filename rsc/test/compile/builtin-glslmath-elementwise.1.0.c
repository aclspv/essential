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
typedef float f32;
typedef f32 __attribute__((ext_vector_type(4))) f32x4;
typedef i32 __attribute__((ext_vector_type(4))) i32x4;
__attribute__((annotate("aclspv_execmodel(5)")))
__attribute__((annotate("aclspv_wrkgroup_size(1,1,1)")))
void t(
    __attribute__((annotate("aclspv_storage_class(1)"))) f32x4* in,
    __attribute__((annotate("aclspv_storage_class(1)"))) i32x4* e,
    __attribute__((annotate("aclspv_storage_class(3)"))) f32x4* out
) {
    *out = __builtin_elementwise_abs(*in);
    *out = __builtin_elementwise_acos(*in);
    *out = __builtin_elementwise_asin(*in);
    *out = __builtin_elementwise_atan(*in);
    *out = __builtin_elementwise_atan2(*in, *in);
    *out = __builtin_elementwise_ceil(*in);
    *out = __builtin_elementwise_cos(*in);
    *out = __builtin_elementwise_cosh(*in);
    *out = __builtin_elementwise_exp(*in);
    *out = __builtin_elementwise_exp2(*in);
    *out = __builtin_elementwise_floor(*in);
    *out = __builtin_elementwise_fma(*in, *in, *in);
    *out = __builtin_elementwise_ldexp(*in, *e);
    *out = __builtin_elementwise_log(*in);
    *out = __builtin_elementwise_log2(*in);
    *out = __builtin_elementwise_max(*in, *in);
    *out = __builtin_elementwise_maximumnum(*in, *in);
    *out = __builtin_elementwise_maxnum(*in, *in);
    *out = __builtin_elementwise_min(*in, *in);
    *out = __builtin_elementwise_minimumnum(*in, *in);
    *out = __builtin_elementwise_minnum(*in, *in);
    *out = __builtin_elementwise_pow(*in, *in);
    *out = __builtin_elementwise_round(*in);
    *out = __builtin_elementwise_roundeven(*in);
    *out = __builtin_elementwise_sin(*in);
    *out = __builtin_elementwise_sinh(*in);
    *out = __builtin_elementwise_sqrt(*in);
    *out = __builtin_elementwise_tan(*in);
    *out = __builtin_elementwise_tanh(*in);
    *out = __builtin_elementwise_trunc(*in);
}
