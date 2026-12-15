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

#include <aclspv/barrier.h>
#include <aclspv/entrypoint.h>
#include <aclspv/int.h>
#include <aclspv/storage_class.h>
#include <aclspv/worksize.h>

__event_t aclspv_grp_async_copy(u32 e, _Workgroup u32* dst
        , _CrossWorkgroup u32* src, u64 n, u64 stride, __event_t ev);
void aclspv_grp_wait_events(u32 e, u32 n, __event_t* list);

__worksize("#1", "#1", "#1")
_Kernel
void k_async_copy(_CrossWorkgroup u32* g, _Workgroup u32* l) {
    u64 n = (u64)*g;
    u64 stride = (u64)l[0];
    __event_t ev = aclspv_grp_async_copy(2, l, g, n, stride, 0);
    aclspv_grp_wait_events(2, 1, &ev);
    l[0] = 1;
}
