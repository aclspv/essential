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

#include <aclspv-dev/barrier.h>
#include <aclspv-dev/entrypoint.h>
#include <aclspv-dev/int.h>
#include <aclspv-dev/storage_class.h>
#include <aclspv-dev/worksize.h>

/* the header's __named_barrier_t IS the carrier: use it directly, since an alias
 * of an annotated typedef loses the marker. */
__named_barrier_t aclspv_nbar_init(u32 n);
__worksize("#1", "#1", "#1")
_GLCompute
void t_nbar(
	_Output u32* out
) {
	u32 n = *out;
	__named_barrier_t b = aclspv_nbar_init(n);
	aclspv_nmembar(b, 2, 264);
	aclspv_nmembar(aclspv_nbar_init(n), 2, 264);
	*out = n;
}
