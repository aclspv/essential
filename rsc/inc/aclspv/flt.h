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

#ifndef	aclspv_flt_h
#define aclspv_flt_h

#include "./flt/custom.h"

typedef __fltalias("__fp4_e2m1")	fp4_e2m1;
typedef __fltalias("__fp6_e2m3")	fp6_e2m3;
typedef __fltalias("__fp6_e3m2")	fp6_e3m2;
typedef __fltalias("__fp8_e4m3")	fp8_e4m3;
typedef __fltalias("__fp8_e5m2")	fp8_e5m2;
typedef __fltalias("__fp8_e8m0")	fp8_e8m0;
typedef __fltalias("__bf16")		bf16;
typedef _Float16			f16;
typedef float				f32;
typedef double				f64;

#endif
