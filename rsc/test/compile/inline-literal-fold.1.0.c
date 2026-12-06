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

typedef int i32;
__attribute__((always_inline)) i32 add3(i32 a) { return a + 3; }
__attribute__((always_inline)) i32 twice(i32 a) { return add3(a + 1); }
__attribute__((annotate("aclspv_execmodel(0)")))
void entry(__attribute__((annotate("aclspv_storage_class(3)"))) i32* out)
{ *out = add3(4) + 1; *out = twice(4); }
