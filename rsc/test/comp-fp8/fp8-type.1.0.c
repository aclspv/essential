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

#define aattr(a)	__attribute__((annotate(a)))
#define flt(a)		aattr(a) __float128
typedef flt("aclspv_fltalias(__fp8_e4m3)") f8a;
typedef flt("aclspv_fltalias(__fp8_e5m2)") f8b;
typedef float f32;
aattr("aclspv_execmodel(5)")
aattr("aclspv_wrkgroup_size(2,2,2)")
void t(
    aattr("aclspv_storage_class(1)") f32* in,
    aattr("aclspv_storage_class(3)") f8a* outa,
    aattr("aclspv_storage_class(3)") f8b* outb
) {
    *outa = (f8a)(*in);
    *outb = (f8b)(*in);
}
