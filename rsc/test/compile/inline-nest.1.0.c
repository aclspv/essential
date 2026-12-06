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

typedef float f32;
inline f32 clamp_lo(f32 x) {
    if (x < 0.0f) return 0.0f;
    return x;
}
inline f32 clamp_both(f32 x) {
    f32 c = clamp_lo(x);
    return clamp_lo(c);
}
__attribute__((annotate("aclspv_execmodel(0)")))
void entry(__attribute__((annotate("aclspv_storage_class(3)"))) f32* out) {
    f32 acc = 0.25f;
    f32 once  = clamp_both(acc);
    f32 twice = clamp_both(once);
    *out = acc + twice;
}
