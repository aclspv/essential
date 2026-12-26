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
#include <aclspv-dev/storage_class.h>
#include <aclspv-dev/worksize.h>

__attribute__((visibility("default")))
i32 exported(i32 x) { return x + 1; }
__attribute__((visibility("hidden")))
i32 hidden_fn(i32 x) { return x + 2; }
i32 plain(i32 x) { return x + 3; }
__attribute__((visibility("default")))
i32 imported_only(i32 x);
_GLCompute
__worksize("#1", "#1", "#1")
void t_export(
	_Output i32* out
) {
	*out = exported(1) + hidden_fn(2) + plain(3)
		+ imported_only(4);
}
