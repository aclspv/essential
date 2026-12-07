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
 * `aclspv/int.h`: the fixed-width scalar aliases every other device header
 * builds on.
 *
 * each alias is used as the pointee of an entry-point argument, so the module
 * must declare the matching OpTypeInt (width and signedness) and request
 * Int8 / Int16 / Int64. the driver checks the declarations; this file only
 * pins that the header's spelling reaches the compiler as the intended type.
 * */

#include <aclspv/int.h>

static u8 add_u8(u8 a, u8 b) { return a + b; }
static i16 add_i16(i16 a, i16 b) { return a + b; }

_GLCompute
__attribute__((annotate("aclspv_wrkgroup_size(1, 1, 1)")))
void t(
    _Workgroup u8* p_u8,
    _Workgroup i8* p_i8,
    _Workgroup u16* p_u16,
    _Workgroup i16* p_i16,
    _Workgroup u32* p_u32,
    _Workgroup i32* p_i32,
    _Workgroup u64* p_u64,
    _Workgroup i64* p_i64
) {
    *p_u8 = (u8)1;
    *p_i8 = (i8)-1;
    *p_u16 = (u16)2;
    *p_i16 = (i16)-2;
    *p_u32 = (u32)3;
    *p_i32 = (i32)-3;
    *p_u64 = (u64)4;
    *p_i64 = (i64)-4;

    *p_u8 = *p_u8 + *p_u8;
    *p_i8 = *p_i8 + *p_i8;
    *p_u16 = *p_u16 + *p_u16;
    *p_i16 = *p_i16 + *p_i16;
    *p_u32 = *p_u32 + *p_u32;
    *p_i32 = *p_i32 + *p_i32;
    *p_u64 = *p_u64 + *p_u64;
    *p_i64 = *p_i64 + *p_i64;

    *p_u8 = (u8)0;
    *p_i16 = (i16)0;

    {
        u8 local = add_u8(*p_u8, *p_u8);
        i16 local2 = add_i16(*p_i16, *p_i16);
        *p_u8 = local;
        *p_i16 = local2;
    }
}
