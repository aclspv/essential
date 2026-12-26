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

#include <aclspv-dev/entrypoint.h>
#include <aclspv-dev/int.h>
#include <aclspv-dev/storage_class.h>

/**
 * integer arithmetic: the four C-conversion rules the carve layer must keep.
 *
 *  - bitwise `& | ^` on integers stay INTEGERS (never `OpBitwiseAnd %bool`);
 *  - bitwise `&` on two bools is integer-promoted to `int`;
 *  - unsigned `< <= > >=` use the UNSIGNED compare instructions;
 *  - mixed unsigned / signed of equal width promotes to UNSIGNED (`u32 % 7`
 *    is `OpUMod %uint`, not `OpSRem %int`), and unary minus on an unsigned
 *    stays unsigned (`OpSNegate %uint`).
 *
 * the driver counts the opcodes and the validator (`spirv-val`) rejects any
 * `OpBitwiseAnd %bool`.
 */

_StorageBuffer
typedef struct { u32 m_x; i32 m_y; } sb_t;

void t_int_arith(sb_t* sb, u32 a, u32 b, i32 c, i32 d) {
	/* bitwise on integers -> integer bitwise ops */
	sb->m_x = a & b;
	sb->m_x = a | b;
	sb->m_x = a ^ b;

	/* bool & bool -> integer promotion */
	sb->m_y = (i32)((c != 0) & (d != 0));

	/* unsigned compare must use U* instructions */
	sb->m_x = (u32)(a < b);
	sb->m_x = (u32)(a <= b);
	sb->m_x = (u32)(a > b);
	sb->m_x = (u32)(a >= b);

	/* signed compare stays S* */
	sb->m_y = (i32)(c < d);

	/* same-width mixed sign promotes to unsigned */
	sb->m_x = a % 7u;
	sb->m_x = a / 7u;

	/* unary minus on an unsigned stays unsigned */
	sb->m_x = -a;
}
