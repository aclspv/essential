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
#include <aclspv-dev/int.h>
#include <aclspv-dev/ray.h>
#include <aclspv-dev/storage_class.h>

/** the callable stage.
 *
 * `_CallableKHR` selects the execution model: the module carries the
 * `RayTracingKHR` capability and the `SPV_KHR_ray_tracing` extension. the
 * stage reads its incoming callable data and writes the callable data back;
 * it may call another callable.
 * */

_CallableKHR
void t_callable(
	_IncomingCallableDataKHR i32* in_cd,
	_CallableDataKHR i32* out_cd,
	_ShaderRecordBufferKHR i32* sbt
) {
	*out_cd = *in_cd + sbt[0];
	aclspv_execute_callable(0, out_cd);
}
