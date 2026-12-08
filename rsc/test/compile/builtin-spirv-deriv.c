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

#include <aclspv/decor.h>
#include <aclspv/deriv.h>
#include <aclspv/entrypoint.h>
#include <aclspv/execmode.h>
#include <aclspv/flt.h>
#include <aclspv/int.h>
#include <aclspv/storage_class.h>

/** the screen-space derivative family, DECLARED by the user (via deriv.h)
 * and lowered in place to core instructions. `fwidth` itself uses clang's
 * own `__builtin_spirv_fwidth`; the fine / coarse forms have no clang name,
 * so they are this project's `aclspv_` builtins. */

__aclspv_ddx(f32, );
__aclspv_ddy(f32, );
__aclspv_ddx_fine(f32, );
__aclspv_fwidth_fine(f32, );
__aclspv_fwidth_coarse(f32, );

/** a POSTFIXED declaration: `_v1` is pasted on so the shader may name two
 * shapes of the same builtin side by side. the matcher must still pick the
 * `fine` spelling, not fall back to a shorter prefix. */
__aclspv_fwidth_fine(f32, _v1);

/** a derivative is valid only in a fragment stage. */
__execmode0("7")
_Fragment
void t(
    _Location0
    _Input f32* in,

    _Location0
    _Output f32* o_fwidth,
    _Location1
    _Output f32* o_ddx,
    _Location2
    _Output f32* o_ddy,
    _Location("3")
    _Output f32* o_ddx_fine,
    _Location("4")
    _Output f32* o_fwidth_fine,
    _Location("5")
    _Output f32* o_fwidth_coarse,
    _Location("6")
    _Output f32* o_fwidth_fine_v1
) {
    f32 x = *in;

    /** one plain derivative through clang's spelling, then each aclspv_
     * form for the fine / coarse instructions. */
    *o_fwidth         = __builtin_spirv_fwidth(x);
    *o_ddx            = aclspv_ddx(x);
    *o_ddy            = aclspv_ddy(x);
    *o_ddx_fine       = aclspv_ddx_fine(x);
    *o_fwidth_fine    = aclspv_fwidth_fine(x);
    *o_fwidth_coarse  = aclspv_fwidth_coarse(x);

    /** the postfixed spelling lowers to the same `OpFwidthFine`, on its own
     * operand so identical-instruction folding cannot hide it. */
    *o_fwidth_fine_v1 = aclspv_fwidth_fine_v1(x + 1.0f);
}
