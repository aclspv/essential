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

f6a shrink_a(f32 x) {
	return (f6a)x;
}

f6b shrink_b(f32 x) {
	return (f6b)x;
}

_GLCompute
__worksize("#2", "#2", "#2")
void t(void) { }
