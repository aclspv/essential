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
#include <aclspv-dev/flt.h>
#include <aclspv-dev/storage_class.h>

/** a straight run of selections: each merge is the next one's single
 * predecessor, so the value-flow chain is far longer than one block's
 * predecessor list. the selections touch c_x only; c_acc is read after all
 * of them, so its value must be carried through the whole chain instead of
 * falling back to a memory seed at a depth bound. */
_Vertex
void vs_main(
	_Input f32* in,
	_Output f32* out
) {
	f32 c_x = *in;
	f32 c_acc = *in;
	if (c_x > 0.0f) c_x = c_x + 1.0f;
	if (c_x > 1.0f) c_x = c_x + 1.0f;
	if (c_x > 2.0f) c_x = c_x + 1.0f;
	if (c_x > 3.0f) c_x = c_x + 1.0f;
	if (c_x > 4.0f) c_x = c_x + 1.0f;
	if (c_x > 5.0f) c_x = c_x + 1.0f;
	if (c_x > 6.0f) c_x = c_x + 1.0f;
	if (c_x > 7.0f) c_x = c_x + 1.0f;
	if (c_x > 8.0f) c_x = c_x + 1.0f;
	if (c_x > 9.0f) c_x = c_x + 1.0f;
	if (c_x > 10.0f) c_x = c_x + 1.0f;
	if (c_x > 11.0f) c_x = c_x + 1.0f;
	if (c_x > 12.0f) c_x = c_x + 1.0f;
	if (c_x > 13.0f) c_x = c_x + 1.0f;
	if (c_x > 14.0f) c_x = c_x + 1.0f;
	if (c_x > 15.0f) c_x = c_x + 1.0f;
	if (c_x > 16.0f) c_x = c_x + 1.0f;
	if (c_x > 17.0f) c_x = c_x + 1.0f;
	if (c_x > 18.0f) c_x = c_x + 1.0f;
	if (c_x > 19.0f) c_x = c_x + 1.0f;
	if (c_x > 20.0f) c_x = c_x + 1.0f;
	if (c_x > 21.0f) c_x = c_x + 1.0f;
	if (c_x > 22.0f) c_x = c_x + 1.0f;
	if (c_x > 23.0f) c_x = c_x + 1.0f;
	if (c_x > 24.0f) c_x = c_x + 1.0f;
	if (c_x > 25.0f) c_x = c_x + 1.0f;
	if (c_x > 26.0f) c_x = c_x + 1.0f;
	if (c_x > 27.0f) c_x = c_x + 1.0f;
	if (c_x > 28.0f) c_x = c_x + 1.0f;
	if (c_x > 29.0f) c_x = c_x + 1.0f;
	if (c_x > 30.0f) c_x = c_x + 1.0f;
	if (c_x > 31.0f) c_x = c_x + 1.0f;
	if (c_x > 32.0f) c_x = c_x + 1.0f;
	if (c_x > 33.0f) c_x = c_x + 1.0f;
	if (c_x > 34.0f) c_x = c_x + 1.0f;
	if (c_x > 35.0f) c_x = c_x + 1.0f;
	if (c_x > 36.0f) c_x = c_x + 1.0f;
	if (c_x > 37.0f) c_x = c_x + 1.0f;
	if (c_x > 38.0f) c_x = c_x + 1.0f;
	if (c_x > 39.0f) c_x = c_x + 1.0f;
	if (c_x > 40.0f) c_x = c_x + 1.0f;
	if (c_x > 41.0f) c_x = c_x + 1.0f;
	if (c_x > 42.0f) c_x = c_x + 1.0f;
	if (c_x > 43.0f) c_x = c_x + 1.0f;
	if (c_x > 44.0f) c_x = c_x + 1.0f;
	if (c_x > 45.0f) c_x = c_x + 1.0f;
	if (c_x > 46.0f) c_x = c_x + 1.0f;
	if (c_x > 47.0f) c_x = c_x + 1.0f;
	if (c_x > 48.0f) c_x = c_x + 1.0f;
	if (c_x > 49.0f) c_x = c_x + 1.0f;
	if (c_x > 50.0f) c_x = c_x + 1.0f;
	if (c_x > 51.0f) c_x = c_x + 1.0f;
	if (c_x > 52.0f) c_x = c_x + 1.0f;
	if (c_x > 53.0f) c_x = c_x + 1.0f;
	if (c_x > 54.0f) c_x = c_x + 1.0f;
	if (c_x > 55.0f) c_x = c_x + 1.0f;
	if (c_x > 56.0f) c_x = c_x + 1.0f;
	if (c_x > 57.0f) c_x = c_x + 1.0f;
	if (c_x > 58.0f) c_x = c_x + 1.0f;
	if (c_x > 59.0f) c_x = c_x + 1.0f;
	if (c_x > 60.0f) c_x = c_x + 1.0f;
	if (c_x > 61.0f) c_x = c_x + 1.0f;
	if (c_x > 62.0f) c_x = c_x + 1.0f;
	if (c_x > 63.0f) c_x = c_x + 1.0f;
	if (c_x > 64.0f) c_x = c_x + 1.0f;
	if (c_x > 65.0f) c_x = c_x + 1.0f;
	if (c_x > 66.0f) c_x = c_x + 1.0f;
	if (c_x > 67.0f) c_x = c_x + 1.0f;
	if (c_x > 68.0f) c_x = c_x + 1.0f;
	if (c_x > 69.0f) c_x = c_x + 1.0f;
	if (c_x > 70.0f) c_x = c_x + 1.0f;
	if (c_x > 71.0f) c_x = c_x + 1.0f;
	if (c_x > 72.0f) c_x = c_x + 1.0f;
	if (c_x > 73.0f) c_x = c_x + 1.0f;
	if (c_x > 74.0f) c_x = c_x + 1.0f;
	if (c_x > 75.0f) c_x = c_x + 1.0f;
	if (c_x > 76.0f) c_x = c_x + 1.0f;
	if (c_x > 77.0f) c_x = c_x + 1.0f;
	if (c_x > 78.0f) c_x = c_x + 1.0f;
	if (c_x > 79.0f) c_x = c_x + 1.0f;
	if (c_x > 80.0f) c_x = c_x + 1.0f;
	if (c_x > 81.0f) c_x = c_x + 1.0f;
	if (c_x > 82.0f) c_x = c_x + 1.0f;
	if (c_x > 83.0f) c_x = c_x + 1.0f;
	if (c_x > 84.0f) c_x = c_x + 1.0f;
	if (c_x > 85.0f) c_x = c_x + 1.0f;
	if (c_x > 86.0f) c_x = c_x + 1.0f;
	if (c_x > 87.0f) c_x = c_x + 1.0f;
	if (c_x > 88.0f) c_x = c_x + 1.0f;
	if (c_x > 89.0f) c_x = c_x + 1.0f;
	if (c_x > 90.0f) c_x = c_x + 1.0f;
	if (c_x > 91.0f) c_x = c_x + 1.0f;
	if (c_x > 92.0f) c_x = c_x + 1.0f;
	if (c_x > 93.0f) c_x = c_x + 1.0f;
	if (c_x > 94.0f) c_x = c_x + 1.0f;
	if (c_x > 95.0f) c_x = c_x + 1.0f;
	if (c_x > 96.0f) c_x = c_x + 1.0f;
	if (c_x > 97.0f) c_x = c_x + 1.0f;
	if (c_x > 98.0f) c_x = c_x + 1.0f;
	if (c_x > 99.0f) c_x = c_x + 1.0f;
	*out = c_acc;
}
