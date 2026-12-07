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
#include <aclspv/storage_class.h>

/**
 * `aclspv/flt.h`: the core floating-point aliases.
 *
 * `f32` and `f64` are unconditional (the narrower encodings are gated by the
 * build switches and have their own families under `comp-f16`, `comp-bf16`
 * and `comp-fp8`). the driver checks that the module declares the matching
 * OpTypeFloat.
 * */

#include <aclspv/flt.h>

_GLCompute
__attribute__((annotate("aclspv_wrkgroup_size(1, 1, 1)")))
void t(
    _Workgroup f32* p_f32,
    _Workgroup f64* p_f64
) {
    *p_f32 = (f32)1.0f;
    *p_f64 = (f64)2.0;

    *p_f32 = *p_f32 + *p_f32;
    *p_f64 = *p_f64 + *p_f64;
    *p_f64 = (f64)*p_f32;
}
