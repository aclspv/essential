/* Copyright 2026 dalmurii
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
 * See the License for the full text, including LLVM Exceptions.
 */

/**
 * `aclspv-dev/barrier.h`'s event carrier `__event_t`: the Kernel async-copy pair.
 *
 * `__event_t` carries the `aclspv_event` marker and becomes `OpTypeEvent`.
 * the shader declares the two `aclspv_grp_*` builtins with the carrier; the
 * module must carry `OpTypeEvent`, `OpGroupAsyncCopy` and `OpGroupWaitEvents`.
 * */

#include <aclspv-dev/barrier.h>
#include <aclspv-dev/entrypoint.h>
#include <aclspv-dev/int.h>
#include <aclspv-dev/storage_class.h>
#include <aclspv-dev/worksize.h>

__event_t aclspv_grp_async_copy(u32 e, _Workgroup u32* dst
		, _CrossWorkgroup u32* src, u64 n, u64 stride, __event_t ev);
void aclspv_grp_wait_events(u32 e, u32 n, __event_t* list);

__worksize("#1", "#1", "#1")
_Kernel
void k_async(_CrossWorkgroup u32* g, _Workgroup u32* l) {
	u64 n = (u64)*g;
	u64 stride = (u64)l[0];
	__event_t ev = aclspv_grp_async_copy(2, l, g, n, stride, 0);
	aclspv_grp_wait_events(2, 1, &ev);
	l[0] = 1;
}
