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

typedef fp4_e2m1 f4;

f4 lit_half(void) { return (f4)0.5f; }
f4 lit_one(void) { return (f4)1.0f; }
f4 lit_three(void) { return (f4)3; }
f4 lit_six(void) { return (f4)6.0f; }
f4 lit_neg(void) { return (f4)-1.5f; }

_GLCompute
__worksize("#1", "#1", "#1")
void t(void) { }
