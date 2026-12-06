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

typedef __attribute__((annotate("aclspv_fltalias(__fp8_e4m3)"))) __float128 f8a;
typedef __attribute__((annotate("aclspv_fltalias(__fp8_e5m2)"))) __float128 f8b;
__attribute__((annotate("aclspv_execmodel(5)")))
__attribute__((annotate("aclspv_wrkgroup_size(1,1,1)")))
void t(
    __attribute__((annotate("aclspv_storage_class(3)"))) f8a* outa,
    __attribute__((annotate("aclspv_storage_class(3)"))) f8b* outb
) {
    *outa = (f8a)0.5f;
    *outb = (f8b)1.0f;
    *outa = (f8a)3;
    *outb = (f8b)0.5f;
}
