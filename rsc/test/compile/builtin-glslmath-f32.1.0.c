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
__attribute__((annotate("aclspv_execmodel(5)")))
__attribute__((annotate("aclspv_wrkgroup_size(1,1,1)")))
void t(
    __attribute__((annotate("aclspv_storage_class(1)"))) f32* in,
    __attribute__((annotate("aclspv_storage_class(3)"))) f32* out
) {
    f32 ip;
    int e;
    *out = __builtin_roundf(*in);
    *out = __builtin_roundevenf(*in);
    *out = __builtin_truncf(*in);
    *out = __builtin_fabsf(*in);
    *out = __builtin_floorf(*in);
    *out = __builtin_ceilf(*in);
    *out = __builtin_sinf(*in);
    *out = __builtin_cosf(*in);
    *out = __builtin_tanf(*in);
    *out = __builtin_asinf(*in);
    *out = __builtin_acosf(*in);
    *out = __builtin_atanf(*in);
    *out = __builtin_sinhf(*in);
    *out = __builtin_coshf(*in);
    *out = __builtin_tanhf(*in);
    *out = __builtin_asinhf(*in);
    *out = __builtin_acoshf(*in);
    *out = __builtin_atanhf(*in);
    *out = __builtin_atan2f(*in, *in);
    *out = __builtin_powf(*in, *in);
    *out = __builtin_expf(*in);
    *out = __builtin_logf(*in);
    *out = __builtin_exp2f(*in);
    *out = __builtin_log2f(*in);
    *out = __builtin_sqrtf(*in);
    *out = __builtin_fminf(*in, *in);
    *out = __builtin_fmaxf(*in, *in);
    *out = __builtin_fminimum_numf(*in, *in);
    *out = __builtin_fmaximum_numf(*in, *in);
    *out = __builtin_fmaf(*in, *in, *in);
    *out = __builtin_ldexpf(*in, 2);
    *out = __builtin_scalbnf(*in, 3);
    *out = __builtin_frexpf(*in, &e);
    *out = __builtin_modff(*in, &ip);
}
