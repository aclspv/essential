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
inline i32 kwd(i32 x) { return x + 1; }
__attribute__((always_inline)) i32 aif(i32 x) { i32 y=x; if(x>0){y=x+1;} return y; }
__attribute__((noinline)) i32 ni(i32 x) { return x + 2; }
__attribute__((annotate("aclspv_execmodel(0)")))
void entry(__attribute__((annotate("aclspv_storage_class(3)"))) i32* out)
{ *out = kwd(1) + ni(2) + aif(3); }
