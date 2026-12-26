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

#include <aclspv-dev/decor.h>
#include <aclspv-dev/entrypoint.h>
#include <aclspv-dev/execmode.h>
#include <aclspv-dev/int.h>
#include <aclspv-dev/storage_class.h>

#define AC(a) __attribute__((annotate(a)))
#include <aclspv-dev/vec.h>

typedef u64 __attribute__((ext_vector_type(3))) u64x3;
_Kernel
__execmode3("17", "#2", "#1", "#1")
void k(
	_Input _WorkgroupSize u64x3 lsize,
	_CrossWorkgroup u64 *out) {
	out[0] = lsize[0];
}
