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

typedef float f4 __attribute__((ext_vector_type(4)));
typedef __attribute__((annotate("aclspv_colmgr")))
    struct { f4 m_col[4]; } f32x4x4;
f32x4x4 passthrough(f32x4x4 m) {
    return m;
}
f32x4x4 aclspv_matmul(f32x4x4, f32x4x4) __attribute__((overloadable));
__attribute__((annotate("aclspv_execmodel(5)")))
__attribute__((annotate("aclspv_wrkgroup_size(1,1,1)")))
void t(
    __attribute__((annotate("aclspv_storage_class(1)"))) f4* in,
    __attribute__((annotate("aclspv_storage_class(3)"))) f4* out
) {
    f32x4x4 m;
    f4 c;
    m.m_col[0] = *in;
    m.m_col[1] += *in;
    m = passthrough(m);
    aclspv_matmul(m, m).m_col[0] = *in;
    c = m.m_col[1];
    *out = c;
}
