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

typedef _Float16 f16;
typedef f16 __attribute__((ext_vector_type(4))) f16x4;
__attribute__((annotate("aclspv_execmodel(5)")))
__attribute__((annotate("aclspv_wrkgroup_size(1,1,1)")))
void t(
    __attribute__((annotate("aclspv_storage_class(1)"))) f16* in,
    __attribute__((annotate("aclspv_storage_class(1)"))) f16x4* vin,
    __attribute__((annotate("aclspv_storage_class(3)"))) f16* out,
    __attribute__((annotate("aclspv_storage_class(3)"))) f16x4* vout
) {
    int e;
    *out = __builtin_roundf16(*in);
    *out = __builtin_roundevenf16(*in);
    *out = __builtin_truncf16(*in);
    *out = __builtin_fabsf16(*in);
    *out = __builtin_floorf16(*in);
    *out = __builtin_ceilf16(*in);
    *out = __builtin_sinf16(*in);
    *out = __builtin_cosf16(*in);
    *out = __builtin_tanf16(*in);
    *out = __builtin_asinf16(*in);
    *out = __builtin_acosf16(*in);
    *out = __builtin_atanf16(*in);
    *out = __builtin_sinhf16(*in);
    *out = __builtin_coshf16(*in);
    *out = __builtin_tanhf16(*in);
    *out = __builtin_atan2f16(*in, *in);
    *out = __builtin_powf16(*in, *in);
    *out = __builtin_expf16(*in);
    *out = __builtin_logf16(*in);
    *out = __builtin_exp2f16(*in);
    *out = __builtin_log2f16(*in);
    *out = __builtin_sqrtf16(*in);
    *out = __builtin_fminf16(*in, *in);
    *out = __builtin_fmaxf16(*in, *in);
    *out = __builtin_fminimum_numf16(*in, *in);
    *out = __builtin_fmaximum_numf16(*in, *in);
    *out = __builtin_fmaf16(*in, *in, *in);
    *out = __builtin_ldexpf16(*in, 2);
    *out = __builtin_frexpf16(*in, &e);
    *vout = __builtin_elementwise_sin(*vin);
    *vout = __builtin_elementwise_sqrt(*vin);
    *vout = __builtin_elementwise_fma(*vin, *vin, *vin);
}
