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

/**
 * a switch with more arms than a block's first predecessor capacity (64): the
 * selection merge is then reached by more than 64 edges, so the value-flow
 * resolution has to carry a phi over 100 diverging values.
 *
 * the predecessor list is a runtime-sized structure (aclcur/load.c): a block
 * hands over one operand per predecessor, and the capacity grows on demand.
 * a fixed capacity would either drop edges (an OpPhi missing operands, which
 * spirv-val rejects) or silently fall back to memory (a seed load per read).
 *
 * the test target is compiled with -DNDEBUG, so every check is an inline
 * branch returning failure.
 * */

#include <aclspv/entrypoint.h>
#include <aclspv/int.h>
#include <aclspv/storage_class.h>
#include <aclspv/worksize.h>

_GLCompute
__worksize("#1", "#1", "#1")
void t_wide_merge(
    _Input i32* in_k,
    _Output i32* out
) {
    i32 k = *in_k;
    i32 r = 0;

    switch (k) {
    case 0:
        r = 0;
        break;
    case 1:
        r = 1;
        break;
    case 2:
        r = 2;
        break;
    case 3:
        r = 3;
        break;
    case 4:
        r = 4;
        break;
    case 5:
        r = 5;
        break;
    case 6:
        r = 6;
        break;
    case 7:
        r = 7;
        break;
    case 8:
        r = 8;
        break;
    case 9:
        r = 9;
        break;
    case 10:
        r = 10;
        break;
    case 11:
        r = 11;
        break;
    case 12:
        r = 12;
        break;
    case 13:
        r = 13;
        break;
    case 14:
        r = 14;
        break;
    case 15:
        r = 15;
        break;
    case 16:
        r = 16;
        break;
    case 17:
        r = 17;
        break;
    case 18:
        r = 18;
        break;
    case 19:
        r = 19;
        break;
    case 20:
        r = 20;
        break;
    case 21:
        r = 21;
        break;
    case 22:
        r = 22;
        break;
    case 23:
        r = 23;
        break;
    case 24:
        r = 24;
        break;
    case 25:
        r = 25;
        break;
    case 26:
        r = 26;
        break;
    case 27:
        r = 27;
        break;
    case 28:
        r = 28;
        break;
    case 29:
        r = 29;
        break;
    case 30:
        r = 30;
        break;
    case 31:
        r = 31;
        break;
    case 32:
        r = 32;
        break;
    case 33:
        r = 33;
        break;
    case 34:
        r = 34;
        break;
    case 35:
        r = 35;
        break;
    case 36:
        r = 36;
        break;
    case 37:
        r = 37;
        break;
    case 38:
        r = 38;
        break;
    case 39:
        r = 39;
        break;
    case 40:
        r = 40;
        break;
    case 41:
        r = 41;
        break;
    case 42:
        r = 42;
        break;
    case 43:
        r = 43;
        break;
    case 44:
        r = 44;
        break;
    case 45:
        r = 45;
        break;
    case 46:
        r = 46;
        break;
    case 47:
        r = 47;
        break;
    case 48:
        r = 48;
        break;
    case 49:
        r = 49;
        break;
    case 50:
        r = 50;
        break;
    case 51:
        r = 51;
        break;
    case 52:
        r = 52;
        break;
    case 53:
        r = 53;
        break;
    case 54:
        r = 54;
        break;
    case 55:
        r = 55;
        break;
    case 56:
        r = 56;
        break;
    case 57:
        r = 57;
        break;
    case 58:
        r = 58;
        break;
    case 59:
        r = 59;
        break;
    case 60:
        r = 60;
        break;
    case 61:
        r = 61;
        break;
    case 62:
        r = 62;
        break;
    case 63:
        r = 63;
        break;
    case 64:
        r = 64;
        break;
    case 65:
        r = 65;
        break;
    case 66:
        r = 66;
        break;
    case 67:
        r = 67;
        break;
    case 68:
        r = 68;
        break;
    case 69:
        r = 69;
        break;
    case 70:
        r = 70;
        break;
    case 71:
        r = 71;
        break;
    case 72:
        r = 72;
        break;
    case 73:
        r = 73;
        break;
    case 74:
        r = 74;
        break;
    case 75:
        r = 75;
        break;
    case 76:
        r = 76;
        break;
    case 77:
        r = 77;
        break;
    case 78:
        r = 78;
        break;
    case 79:
        r = 79;
        break;
    case 80:
        r = 80;
        break;
    case 81:
        r = 81;
        break;
    case 82:
        r = 82;
        break;
    case 83:
        r = 83;
        break;
    case 84:
        r = 84;
        break;
    case 85:
        r = 85;
        break;
    case 86:
        r = 86;
        break;
    case 87:
        r = 87;
        break;
    case 88:
        r = 88;
        break;
    case 89:
        r = 89;
        break;
    case 90:
        r = 90;
        break;
    case 91:
        r = 91;
        break;
    case 92:
        r = 92;
        break;
    case 93:
        r = 93;
        break;
    case 94:
        r = 94;
        break;
    case 95:
        r = 95;
        break;
    case 96:
        r = 96;
        break;
    case 97:
        r = 97;
        break;
    case 98:
        r = 98;
        break;
    case 99:
        r = 99;
        break;
    default:
        r = 0 - 1;
        break;
    }

    *out = r;
}
