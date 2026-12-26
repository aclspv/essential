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

/**
 * `aclspv-dev/worksize.h` with MIXED operands: one `&` and two `#`.
 *
 * each operand is decided on its own — a `&` becomes a specialization constant
 * and a `#` stays a plain constant — so one `aclspv_wrkgroup_size_id` produces
 * BOTH kinds at once:
 *
 *     OpExecutionModeId %t LocalSizeId %18 %int_2 %int_4
 *     %18 = OpSpecConstant %int 1
 *     %int_2 = OpConstant %int 2
 *     %int_4 = OpConstant %int 4
 *
 * a single `&` is enough to put the declaration behind the SPIR-V 1.2 rule, so
 * this is compiled at 1.2.
 * */

#include <aclspv-dev/entrypoint.h>
#include <aclspv-dev/int.h>
#include <aclspv-dev/storage_class.h>
#include <aclspv-dev/worksize.h>

_GLCompute
__worksize("&1", "#2", "#4")
void t(
	_StorageBuffer u32* out
) {
	out[0] = 1;
}
