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

#include <aclspv/storage_class.h>
#include <aclspv/entrypoint.h>

/**
 * `rsc/inc/stdint.h`: the C spelling of the integer aliases. it is a thin
 * layer over `aclspv/int.h`, so this pins that the include chain resolves and
 * that the standard names reach the same SPIR-V types.
 * */

#include <stdint.h>

_GLCompute
__attribute__((annotate("aclspv_wrkgroup_size(1, 1, 1)")))
void t(
    _Workgroup int8_t* p_i8,
    _Workgroup int16_t* p_i16,
    _Workgroup int32_t* p_i32,
    _Workgroup int64_t* p_i64,
    _Workgroup uint8_t* p_u8,
    _Workgroup uint16_t* p_u16,
    _Workgroup uint32_t* p_u32,
    _Workgroup uint64_t* p_u64
) {
    *p_i8 = (int8_t)-1;
    *p_i16 = (int16_t)-2;
    *p_i32 = (int32_t)-3;
    *p_i64 = (int64_t)-4;
    *p_u8 = (uint8_t)1;
    *p_u16 = (uint16_t)2;
    *p_u32 = (uint32_t)3;
    *p_u64 = (uint64_t)4;

    *p_i8 = *p_i8 + *p_i8;
    *p_i16 = *p_i16 + *p_i16;
    *p_i32 = *p_i32 + *p_i32;
    *p_i64 = *p_i64 + *p_i64;
    *p_u8 = *p_u8 + *p_u8;
    *p_u16 = *p_u16 + *p_u16;
    *p_u32 = *p_u32 + *p_u32;
    *p_u64 = *p_u64 + *p_u64;

    *p_u8 = (uint8_t)0;
    *p_i16 = (int16_t)0;

    /* a conversion from an out-of-range value masks to the target width; the
     * constant word still has to be sign-extended for the validator. */
    *p_i8 = (int8_t)200;
    *p_u8 = (uint8_t)300;
}
