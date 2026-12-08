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

#include <aclspv/decor.h>
#include <aclspv/entrypoint.h>
#include <aclspv/int.h>
#include <aclspv/storage_class.h>
#include <aclspv/vec.h>

#define AC(a) __attribute__((annotate(a)))
#include <aclspv/worksize.h>

typedef u64 __attribute__((ext_vector_type(3))) u64x3;
_Kernel
__worksize("#1", "#1", "#1")
void k(
    _Input _EnqueuedWorkgroupSize u64x3 *ews,
    _Input _SubgroupSize u32 *sgs,
    _Input _SubgroupMaxSize u32 *sgm,
    _Input _NumSubgroups u32 *nsg,
    _Input _NumEnqueuedSubgroups u32 *nes,
    _Input _SubgroupId u32 *sgid,
    _Input _SubgroupLocalInvocationId u32 *slid,
    _CrossWorkgroup u32 *out) {
    out[0] = (u32)(*ews)[0] + *sgs + *sgm + *nsg + *nes + *sgid + *slid;
}
