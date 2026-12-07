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

#ifndef	aclspv_mat_h
#define aclspv_mat_h

#include "./vec.h"

/** @file mat.h
 *
 * the matrix family: the ordinary matrix, and the cooperative one.
 *
 * C has no matrix type. a matrix is a STRUCT of one array of column vectors —
 * the wrapper is what lets a matrix be passed and returned by value, where a
 * bare array would decay to a pointer — and a marker is what makes the struct
 * a matrix.
 *
 * a shader writes the marker it means: `__col_major` / `__row_major` for an
 * ordinary matrix, `__mat_coop(...)` for a cooperative one. */

/** the row count and the column count are the tile's shape, and the element is
 * the column vector's. */
#define	__mat(ty, columns)	\
	struct { ty m_col[columns]; } __attribute__((annotate("aclspv_colmgr")))

/** @name major order
 *
 * how the columns sit in memory. column-major is the SPIR-V default and what a
 * transposed-free module uses; row-major stores a row contiguously.
 * */
#define	__col_major		__attribute__((annotate("aclspv_colmgr")))
#define	__row_major		__attribute__((annotate("aclspv_rowmgr")))

/** @name cooperative matrix
 *
 * `aclspv_mat_coop(scope, use)` makes the struct an
 * `OpTypeCooperativeMatrixKHR` — a DIFFERENT SPIR-V type from `OpTypeMatrix`,
 * so the two never convert implicitly.
 *
 * each operand MUST carry its marker, because the compiler compares VALUES:
 * `#` is a literal and `&` is a specialization-constant id. a bare integer is
 * refused.
 *
 * `#scope`: `#3` subgroup, `#2` workgroup.
 * `#use`: `#0` matrix A, `#1` matrix B, `#2` accumulator.
 * */
#define	__mat_coop(scope, use)	\
	__attribute__((annotate("aclspv_mat_coop(" scope ", " use ")")))

/** the three uses a shader names most, at the subgroup scope: matrix A,
 * matrix B, and the accumulator. */
#define	__mat_coop_a		__mat_coop("#3", "#0")
#define	__mat_coop_b		__mat_coop("#3", "#1")
#define	__mat_coop_acc		__mat_coop("#3", "#2")

/** `aclspv_mat_coop_transpose`: the cooperative matrix is converted as if it
 * were transposed. it applies to the CONVERSION, not the storage, and only a
 * cooperative matrix has one — the ordinary transpose is the
 * `aclspv_mat_transpose` builtin, which is a call, not an annotation. */
#define	__mat_coop_transpose	__attribute__((annotate("aclspv_mat_coop_transpose")))

#endif
