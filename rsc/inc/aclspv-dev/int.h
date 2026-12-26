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

#ifndef	aclspv_int_h
#define aclspv_int_h

/** fixed-width aliases.
 *
 * the spellings come from the compiler's own width macros, not from
 * `char`/`short`/`int`/`long`: a data model where `long` is 32 bits (LLP64)
 * would otherwise make `u64`/`i64` wrong. the device frontend is clang, which
 * defines all eight unconditionally.
 * */
typedef __UINT8_TYPE__	u8;
typedef __UINT16_TYPE__	u16;
typedef __UINT32_TYPE__	u32;
typedef __UINT64_TYPE__	u64;

typedef __INT8_TYPE__	i8;
typedef __INT16_TYPE__	i16;
typedef __INT32_TYPE__	i32;
typedef __INT64_TYPE__	i64;

#endif
