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
    __attribute__((annotate("aclspv_storage_class(3)"))) f32* out
) {
    *out = __builtin_roundf(0.5f);
    *out = __builtin_roundevenf(0.5f);
    *out = __builtin_truncf(0.5f);
    *out = __builtin_fabsf(-0.5f);
    *out = __builtin_floorf(0.5f);
    *out = __builtin_ceilf(0.5f);
    *out = __builtin_sinf(0.5f);
    *out = __builtin_cosf(0.5f);
    *out = __builtin_tanf(0.5f);
    *out = __builtin_asinf(0.5f);
    *out = __builtin_acosf(0.5f);
    *out = __builtin_atanf(0.5f);
    *out = __builtin_sinhf(0.5f);
    *out = __builtin_coshf(0.5f);
    *out = __builtin_tanhf(0.5f);
    *out = __builtin_asinhf(0.5f);
    *out = __builtin_acoshf(1.5f);
    *out = __builtin_atanhf(0.5f);
    *out = __builtin_atan2f(0.5f, 0.25f);
    *out = __builtin_powf(0.5f, 0.5f);
    *out = __builtin_expf(0.5f);
    *out = __builtin_logf(0.5f);
    *out = __builtin_exp2f(0.5f);
    *out = __builtin_log2f(0.5f);
    *out = __builtin_sqrtf(0.5f);
    *out = __builtin_fminf(0.5f, 0.25f);
    *out = __builtin_fmaxf(0.5f, 0.25f);
    *out = __builtin_fminimum_numf(0.5f, 0.25f);
    *out = __builtin_fmaximum_numf(0.5f, 0.25f);
    *out = __builtin_fmaf(0.5f, 0.5f, 0.25f);
    *out = __builtin_elementwise_sin(0.5f);
    *out = __builtin_elementwise_pow(0.5f, 0.5f);
    *out = __builtin_elementwise_fma(0.5f, 0.5f, 0.25f);
}
