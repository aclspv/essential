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

#include <aclspv-dev/entrypoint.h>
#include <aclspv-dev/flt.h>
#include <aclspv-dev/storage_class.h>

#include <aclspv-dev/worksize.h>

typedef fp6_e2m3 f6a;
typedef fp6_e3m2 f6b;

f6a a_half(void) { return (f6a)0.5f; }
f6a a_one(void) { return (f6a)1.0f; }
f6a a_three(void) { return (f6a)3; }
f6a a_max(void) { return (f6a)7.5f; }
f6a a_neg(void) { return (f6a)-1.0f; }

f6b b_half(void) { return (f6b)0.5f; }
f6b b_one(void) { return (f6b)1.0f; }
f6b b_three(void) { return (f6b)3; }
f6b b_max(void) { return (f6b)28.0f; }
f6b b_neg(void) { return (f6b)-1.0f; }

_GLCompute
__worksize("#1", "#1", "#1")
void t(void) { }
