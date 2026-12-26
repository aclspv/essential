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
#include <aclspv-dev/int.h>
#include <aclspv-dev/worksize.h>

/** a task entry point calling the emit with only two group counts. the
 * builtin takes three (and an optional payload), so the call is refused. */

void aclspv_emit_mesh_tasks(unsigned, unsigned, unsigned);

_TaskEXT
__worksize("#32", "#1", "#1")
void t_bad_argc(void) {
	aclspv_emit_mesh_tasks(1, 2);
}
