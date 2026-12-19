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

#ifndef aclexpr_op_h
#define aclexpr_op_h

#include <aclty/vec.h>
#include <acltrl.h>

/** some installed SPIR-V headers predate the QCOM vector image extension.
 * the enumerants are stable, so spell the missing ones here. */
#ifndef SpvOpImageVectorReadQCOM
#define SpvOpImageVectorReadQCOM	((enum SpvOp_)4537)
#endif
#ifndef SpvOpImageVectorWriteQCOM
#define SpvOpImageVectorWriteQCOM	((enum SpvOp_)4538)
#endif
#ifndef SpvCapabilityVectorImageOperationsQCOM
#define SpvCapabilityVectorImageOperationsQCOM	((enum SpvCapability_)4509)
#endif

/** `SPV_EXT_ocp_microscaling_types` is younger than most installed headers.
 * `aclspv_bitcast_extract` is the only lane that needs its instruction, so the
 * enumerants are spelled here as well. */
#ifndef SpvOpBitcastExtractEXT
#define SpvOpBitcastExtractEXT		((enum SpvOp_)4195)
#endif
#ifndef SpvCapabilityBitcastExtractEXT
#define SpvCapabilityBitcastExtractEXT	((enum SpvCapability_)4232)
#endif

/** @file op.h
 *
 * THE SCALE RECORD. an expression's op lives in a "scale": one WORD vector,
 * laid out as
 *
 *	+----+---------+---------+-------+--------+---------------+---------------+
 *	| n  | spec-op | restyid | resid | opcode | op[0..n-1]    | x[0..n-1]     |
 *	+----+---------+---------+-------+--------+---------------+---------------+
 *	  0       1         2        3       4      5 .. 5+n-1      5+n .. 5+2n-1
 *
 *  - word 0 is ACLEXPR_OPBINCFG_NUMOPRND: n, the operand count.
 *  - words 1..4 are ACLEXPR_OPBINCFG_SPECCONSTANTOP, _RESTYID, _RESID and
 *    _OPCODE — reserved slots of the op, not operands.
 *  - ACLEXPR_OPBINCFG_END is the HEADER LENGTH, 5: the first operand id sits
 *    at index END, and the extras follow the operand ids:
 *
 *	extras = (aclexpr_opbincfg_extra*)
 *		&buf[ACLEXPR_OPBINCFG_END + buf[ACLEXPR_OPBINCFG_NUMOPRND]];
 *
 *    carve.c and visit.c must agree on that one expression; it is the only
 *    place the two halves of the walk meet.
 *  - there is ONE extra per operand: x[i] carries what op[i]'s own carve
 *    produced, so a lane reads its operands' extras as
 *    `rdwr_lst_extra[0 .. n-1]`. the op's OWN extra is not in the scale — the
 *    walk hands the lane a zeroed local and then stores it into the PARENT's
 *    slot for the operand it was (see visit.c).
 *  - everything here lives INSIDE the scale vector, which grows: a pointer
 *    into it is stale after any push or frame grow. resolve it through a COPY
 *    of the scale (aclscale_last_copy) with the vector's current base.
 * */
enum ACLEXPR_OPBINCFG_ {
	/** word 0: the operand count. every offset below depends on it, and the
	 * extras begin right after the operand ids it counts. */
	ACLEXPR_OPBINCFG_NUMOPRND,

	/** @see ./literal.h */

	ACLEXPR_OPBINCFG_SPECCONSTANTOP,
	ACLEXPR_OPBINCFG_RESTYID,
	ACLEXPR_OPBINCFG_RESID,
	/** word 4: the ACLEXPR_OP_ this scale is. */
	ACLEXPR_OPBINCFG_OPCODE,
	/** word 5: NOT a field — the header's length, i.e. the index of the first
	 * operand id. `buf[END + i]` is operand i, and the extras start at
	 * `END + n`. see the record layout above. */
	ACLEXPR_OPBINCFG_END
};

enum ACLEXPR_OP_ {
	ACLEXPR_OP1_EXPLICIT_CAST,
	/** `aclspv_bitcast...`: OpBitcast. one operand, and the call's own type is
	 * the result type. the name is matched as a PREFIX. */
	ACLEXPR_OP1_BITCAST,
	ACLEXPR_OP1_POSTINC,
	ACLEXPR_OP1_PREINC,
	ACLEXPR_OP1_POSTDEC,
	ACLEXPR_OP1_PREDEC,
	/** composite member read (`s.b`): OpCompositeExtract. result type is
	 * the member type (RESTYID); the member index rides in the scale's
	 * extra[1] literal. */
	ACLEXPR_OP1_MEMBERREAD,

	/** address-of (`&x`): emits no instruction of its own. the result is
	 * the operand register's m_addr — identity for a var (its
	 * OpVariable / OpFunctionParameter result id), one freshly appended
	 * OpAccessChain for a view. RESTYID is resolved at carve time: a
	 * pointer type needs the operand's storage class. */
	ACLEXPR_OP1_ADDRESS,
	/** dereference read (`*p`): OpLoad from the operand's pointer value. */
	ACLEXPR_OP1_DEREF,
	/** logical not (`!x`): cast the operand to bool, then OpLogicalNot.
	 * like comparisons, the result is bool; the C int result comes from the
	 * implicit cast at the use site. */
	ACLEXPR_OP1_NOT,
	/** bitwise not (`~x`): OpNot on the promoted integer type. */
	ACLEXPR_OP1_BITNOT,

	/** one GLSL.std.450 float math builtin: the `__builtin_*f` / `*f16`
	 * spellings and the `__builtin_elementwise_*` family. a builtin names
	 * one instruction (ACLEXPR_OPBINCFG_RESID) and carries one, two, or
	 * three operands; a spelling whose signature fixes the operand type
	 * carries it in ACLEXPR_OPBINCFG_RESTYID, while the generic elementwise
	 * spelling leaves it 0 and lets the operand type decide. */
	ACLEXPR_OPN_GLSL_MATH,
	/** one OpenCL.std float math builtin.  the same spellings as the GLSL
	 * family, but the lane selects the OpenCL extinst set and instruction
	 * numbers.  the scale layout is identical. */
	ACLEXPR_OPN_CL_MATH,

#if	__ACLSPV_MATH_NR
	ACLEXPR_OP1_RSQRTF_NR,
#endif

	ACLEXPR_OP2_ADD,
	ACLEXPR_OP2_ADDASS,
	ACLEXPR_OP2_SUB,
	ACLEXPR_OP2_SUBASS,
	ACLEXPR_OP2_MUL,
	ACLEXPR_OP2_MULASS,
	ACLEXPR_OP2_REM,
	ACLEXPR_OP2_REMASS,
	ACLEXPR_OP2_DIV,
	ACLEXPR_OP2_DIVASS,

	ACLEXPR_OP2_SHL,
	ACLEXPR_OP2_SHLASS,
	ACLEXPR_OP2_SHR,
	ACLEXPR_OP2_SHRASS,

	ACLEXPR_OP2_ASSIGN,
	/** comma (`a, b`): both sides are evaluated; the value is the right
	 * operand. emits no instruction of its own. */
	ACLEXPR_OP2_COMMA,
	/** composite member write (`s.b = x`): OpCompositeInsert into the base
	 * register, then store. the RHS id rides in operand slot 1; the base
	 * register and the member index are re-derived from the MemberRefExpr
	 * lvalue cursor (extra[0].m_cursor) at carve time. */
	ACLEXPR_OP2_MEMBERWRITE,
	/** dereference write (`*p = x`): OpStore through the pointer of the
	 * deref lvalue, which is re-derived from the lvalue cursor
	 * (extra[0].m_cursor) exactly like the member-write carve does. the
	 * RHS id rides in operand slot 1. */
	ACLEXPR_OP2_DEREFWRITE,
	/** subscript as an assignment target (`a[i] = v`): build the view, then
	 * OpStore through it. routed from the assign lane the way MEMBERWRITE
	 * is, and — like it — an op2 because the assign scale carries the RHS
	 * in operand slot 1. */
	ACLEXPR_OP2_SUBSCRIPTWRITE,
	/** array subscript (`a[i]`): an ALIAS2 view of the array register at
	 * the index, read back with OpLoad. two operands — the array and the
	 * index — so it dispatches through the op2 carve chain, not op1. */
	ACLEXPR_OP2_SUBSCRIPT,

	ACLEXPR_OP2_SLT,
	ACLEXPR_OP2_SLE,
	ACLEXPR_OP2_SGT,
	ACLEXPR_OP2_SGE,
	ACLEXPR_OP2_EQ,
	ACLEXPR_OP2_NE,

	ACLEXPR_OP2_AND,
	ACLEXPR_OP2_AND_L,
	ACLEXPR_OP2_AND_A,
	ACLEXPR_OP2_OR,
	ACLEXPR_OP2_OR_L,
	ACLEXPR_OP2_OR_A,
	ACLEXPR_OP2_XOR,
	ACLEXPR_OP2_XOR_A,

	/** matrix product (`aclspv_matmul`): OpMatrixTimesMatrix,
	 * OpMatrixTimesVector or OpVectorTimesMatrix, chosen from the operand
	 * types. */
	ACLEXPR_OP2_MATMUL,

	/** element-wise matrix sum and difference (`aclspv_matadd`,
	 * `aclspv_matsub`): OpFAdd / OpFSub over the whole matrix. */
	ACLEXPR_OP2_MATADD,
	ACLEXPR_OP2_MATSUB,

	/** cooperative matrix index-to-coordinate (`aclspv_mat_coop_get_coord`):
	 * OpCooperativeMatrixGetCoordinateEXT. */
	ACLEXPR_OP2_COOPCOORD,

	/** bit-field extract with a re-type (`aclspv_bitcast_extract`):
	 * OpBitcastExtractEXT, which reads the `Offset`-th bit of `Base` as the
	 * result type (`SPV_EXT_ocp_microscaling_types`). two operands — the base
	 * and the offset — so it dispatches through the op2 carve chain. */
	ACLEXPR_OP2_BITCASTEXTRACT,

	/** intersection report (`aclspv_report_intersection`):
	 * OpReportIntersectionKHR. two operands — the hit T (f32) and the hit
	 * kind (u32) — with a bool result. */
	ACLEXPR_OP2_REPORTINTERSECTION,

	/** cooperative matrix reduction (`aclspv_mat_coop_reduce`):
	 * OpCooperativeMatrixReduceEXT, whose combiner is a function ID. */
	ACLEXPR_OPN_COOPREDUCE,

	/** cooperative matrix per-element operation (`aclspv_mat_coop_perelm`):
	 * OpCooperativeMatrixPerElementOpEXT, whose function is an id. */
	ACLEXPR_OPN_COOPPERELM,

	/** diagonal matrix build (`aclspv_matdiag`): the operand's components
	 * fill the diagonal of the result matrix. */
	ACLEXPR_OP1_MATDIAG,

	/** matrix re-type (`aclspv_matcvrt`): two c matrix types that name one
	 * SPIR-V type convert into each other with no instruction. */
	ACLEXPR_OP1_MATCVRT,

	/** matrix transpose (`aclspv_mat_transpose`): OpTranspose, whose result
	 * is the mirror-shaped matrix. */
	ACLEXPR_OP1_MATTRANSP,

	/** cooperative matrix use conversion (`aclspv_mat_coop_cvrtuse`):
	 * OpCooperativeMatrixConvertUseEXT, decorated with
	 * CooperativeMatrixTransposeEXT when the call asks for one. */
	ACLEXPR_OP1_COOPCVRTUSE,

	/** named barrier creation (`aclspv_nbar_init`):
	 * OpNamedBarrierInitialize, whose result is the opaque
	 * OpTypeNamedBarrier value. */
	ACLEXPR_OP1_NBARINIT,

	/** `c ? t : f` — OpSelect(condition, true, false). */
	ACLEXPR_OP3_COND,

	/** `__builtin_shufflevector(v1, v2, ...)` — OpVectorShuffle. the mask
	 * components are literal words, not value operands. */
	ACLEXPR_OPN_SHUFFLE,

	/** a call to a user function: OpFunctionCall. operands are the
	 * arguments; the callee's OpFunction id rides in
	 * ACLEXPR_OPBINCFG_SPECCONSTANTOP and its function type in
	 * ACLEXPR_OPBINCFG_RESID, because the callee is not an operand value. */
	ACLEXPR_OPN_CALL,

	/** one `aclspv_img_*` builtin: the image-instruction family. the
	 * concrete SpvOp rides ACLEXPR_OPBINCFG_SPECCONSTANTOP, and the
	 * `ImageOperands` mask is a literal word in the scale's meta extras. */
	ACLEXPR_OPN_IMG,
	/** one OpenCL `aclspv_img_*` builtin.  The OpenCL image type has
	 * Sampled=0 and an access qualifier, so read/write and the size/format
	 * queries have their own lane. */
	ACLEXPR_OPN_IMG_CL,

	/** one `aclspv_atom_*` builtin: the atomic-instruction family. the
	 * value operands are the pointer followed by the value(s); the scope /
	 * memory-semantics words are CONSTANTS and ride in the scale's meta
	 * extras, not in the operand stream. ACLEXPR_OPBINCFG_SPECCONSTANTOP
	 * names the family (see ACLEXPR_ATOM_), and the carve picks the concrete
	 * SpvOp from the pointee type. */
	ACLEXPR_OPN_ATOM,
	/** one OpenCL `aclspv_atom_*` builtin.  The atomic opcodes are the core
	 * SPIR-V ones, but OpenCL restricts the pointee and storage class, so the
	 * carve is a separate lane.  The scale layout is identical. */
	ACLEXPR_OPN_ATOM_CL,

	/** `aclspv_compose...`: OpCompositeConstruct. the operands are the
	 * constituents in SPIR-V order; the result type is the call's own type.
	 * the name is matched as a PREFIX, so one lowering serves every
	 * signature a c declaration needs. */
	ACLEXPR_OPN_COMPOSE,

	/** N-ary: variable operand count (see OPN_ stages) */
	ACLEXPR_OPN_INITLIST,

	/** `aclspv_coopload(p [, stride])`: OpCooperativeMatrixLoadKHR. */
	ACLEXPR_OPN_COOPLOAD,

	/** `aclspv_coopstore(p, m [, stride])`: OpCooperativeMatrixStoreKHR. */
	ACLEXPR_OPN_COOPSTORE,

	/** `aclspv_mat_coop_fma(a, b, c [, operands])`:
	 * OpCooperativeMatrixMulAddKHR, a product plus an accumulator. */
	ACLEXPR_OPN_COOPFMA,

	/** `aclspv_mat_coop_len(m)`: OpCooperativeMatrixLengthKHR, the component
	 * count the implementation gives that matrix type. */
	ACLEXPR_OPN_COOPLEN,

	/** one `aclspv_grp_*` / `aclspv_subgrp_*` builtin: a group or subgroup
	 * (non-uniform) instruction from SPIR-V 3.3.21. ONE lane lowers forty-odd
	 * of them, so the concrete SpvOp rides ACLEXPR_OPBINCFG_SPECCONSTANTOP
	 * instead of a distinct ACLEXPR_OP_ per instruction — the same split
	 * ACLEXPR_OPN_ATOM makes for the atomics.
	 *
	 * the execution scope and the `GroupOperation` word are the two operands
	 * that are not free values: the scope has to be a CONSTANT, and the
	 * operation is a LITERAL of the instruction rather than an id at all.
	 * the scope is still an operand — an `IdScope` is an id — so it is
	 * cascaded and made the u32 the instruction wants; the operation rides
	 * the scale's meta extras and is emitted verbatim. */
	ACLEXPR_OPN_GROUP
};

/** what a group instruction needs besides its operand ids.
 *
 * these sit in the scale's meta extras, AFTER the operand extras: meta extra
 * `i` is `extras[NUMOPRND + i]`, resolved through the same index the operand
 * extras use — see the record layout in this header. */
enum ACLEXPR_GROUP_CONST_ {
	/** the `GroupOperation` word, which IS a literal of the instruction. */
	ACLEXPR_GROUP_CONST_GROUPOP,
	/** which of the optional operands the instruction carries, see
	 * ACLEXPR_GROUP_SHAPE_. */
	ACLEXPR_GROUP_CONST_SHAPE,
	/** what the declared result is allowed to be, see
	 * ACLEXPR_GROUP_RES_. it rides the scale because the rule is a property
	 * of the table the visit already matched, not of the opcode name. */
	ACLEXPR_GROUP_CONST_RES,
	/** the kind of each value operand, packed 8 bits apiece (see
	 * ACLEXPR_GROUP_VAL_): operand 0 is the low byte. */
	ACLEXPR_GROUP_CONST_VALKIND,
	/** the kind of value operands 4..7, packed the same way: one word holds
	 * four operand kinds, and an instruction with five or six value operands
	 * (`OpGroupAsyncCopy`) needs the second word. */
	ACLEXPR_GROUP_CONST_VALKIND2,
	ACLEXPR_GROUP_CONST_MAX
};

/** the operands a group instruction carries, beyond its value operands.
 *
 * the bits are derived ONCE, from the builtin's table entry, and carried to
 * the carve: re-deriving them from the opcode there would put the same
 * knowledge in two places. */
enum ACLEXPR_GROUP_SHAPE_ {
	/** operand 0 is the execution scope. */
	ACLEXPR_GROUP_SHAPE_SCOPE	= 0x1,
	/** the instruction takes a `GroupOperation` literal. */
	ACLEXPR_GROUP_SHAPE_GROUPOP	= 0x2,
	/** the instruction takes the optional trailing `ClusterSize`. */
	ACLEXPR_GROUP_SHAPE_CLUSTER	= 0x4
};

/** what a group instruction's declared result may be.
 *
 * the rule belongs to the instruction, so it is looked up with the builtin and
 * carried to the carve rather than re-decided there. */
enum ACLEXPR_GROUP_RES_ {
	/** the result is the value operand's own type, which spir-v requires to
	 * be identical — the arithmetic, shuffle and broadcast forms. */
	ACLEXPR_GROUP_RES_SAME,
	/** a scalar bool: the vote, elect and ballot-extract forms. */
	ACLEXPR_GROUP_RES_BOOL,
	/** a four-component 32-bit unsigned vector: the ballot mask. */
	ACLEXPR_GROUP_RES_BALLOT,
	/** a 32-bit integer scalar: the ballot count and the bit searches. */
	ACLEXPR_GROUP_RES_I32,
	/** an `OpTypeEvent`: the async copy's event object. */
	ACLEXPR_GROUP_RES_EVENT,
	/** no result at all: `OpGroupWaitEvents` is result-less. */
	ACLEXPR_GROUP_RES_NONE
};

/** what one value operand is allowed to be.
 *
 * the rule is the instruction's, so it travels with the builtin the way the
 * result rule does, and the operand ids alone cannot carry it: an id says
 * nothing about the type it names. */
enum ACLEXPR_GROUP_VAL_ {
	/** the execution scope: an `IdScope` operand the caller wrote as an
	 * integer constant expression, made the u32 the instruction wants. */
	ACLEXPR_GROUP_VAL_SCOPE,
	/** anything the instruction can take — the arithmetic operands, whose type
	 * the result type already constrains. */
	ACLEXPR_GROUP_VAL_ANY,
	/** a scalar bool: a predicate, or the value an equal-vote reads. */
	ACLEXPR_GROUP_VAL_BOOL,
	/** the four-component 32-bit ballot mask. */
	ACLEXPR_GROUP_VAL_BALLOT,
	/** a 32-bit integer scalar: an invocation index, a delta, a direction
	 * or a cluster size. */
	ACLEXPR_GROUP_VAL_I32,
	/** an `OpTypeEvent`: the Event operand of `OpGroupAsyncCopy`. */
	ACLEXPR_GROUP_VAL_EVENT,
	ACLEXPR_GROUP_VAL_MAX
};

/** the largest value-operand count a group instruction takes.
 *
 * `OpGroupBroadcast` and the shuffles take two values; the arithmetic forms
 * take an operation plus one, and a cluster size is one more, so three values
 * plus the scope is the ceiling. `OpGroupAsyncCopy` takes five values after
 * the scope (destination, source, num elements, stride, event), which is the
 * real ceiling. */
enum {
	ACLEXPR_GROUP_MAX_VAL	= 6,
	/** one per ACLEXPR_GROUP_CONST_. */
	ACLEXPR_GROUP_MAX_CONST	= ACLEXPR_GROUP_CONST_MAX
};

/** the atomic-instruction family, carried in ACLEXPR_OPBINCFG_SPECCONSTANTOP.
 *
 * the concrete SpvOp is not fixed here: the carve chooses it from the
 * pointee type. `min` / `max` become OpAtomicSMin or OpAtomicUMin depending on
 * the pointee's signedness, and `add` / `min` / `max` become the F*EXT form
 * for a floating-point pointee. */
enum ACLEXPR_ATOM_ {
	ACLEXPR_ATOM_LOAD,
	ACLEXPR_ATOM_STORE,
	ACLEXPR_ATOM_EXCHANGE,
	ACLEXPR_ATOM_COMPARE_EXCHANGE,
	ACLEXPR_ATOM_INCREMENT,
	ACLEXPR_ATOM_DECREMENT,
	ACLEXPR_ATOM_ADD,
	ACLEXPR_ATOM_SUB,
	ACLEXPR_ATOM_MIN,
	ACLEXPR_ATOM_MAX,
	ACLEXPR_ATOM_AND,
	ACLEXPR_ATOM_OR,
	ACLEXPR_ATOM_XOR
};

/** the largest atomic shapes: compare-exchange has three value operands and
 * three constant words (scope, equal semantics, unequal semantics). */
enum {
	ACLEXPR_ATOM_MAX_VAL	= 3,
	ACLEXPR_ATOM_MAX_CONST	= 3
};

/** "this instruction carries no such operand".
 *
 * a scope, a `GroupOperation` word and a cluster size are all small
 * enumerants, so the all-ones word cannot be one of them. */
#define	ACLEXPR_GROUP_NONE	((aclspv_wrd_t)0xFFFFFFFFu)

typedef struct {
	aclspv_wrd_t	m_type_original;
	aclspv_wrd_t	m_mask_literal;
	acltrl_t	m_literal;
	CXCursor	m_cursor;

	/** see ACLEXPR_OPCFGX_STATE0_ */
	aclspv_wrd_t	m_state0;

	union {
		struct {
			aclspv_id_t	m_parent;
		} m_bool1;

		/** the view register a view-rooted l-value read named
		 * (`p->m`, `(*p).m`, `*p`), valid under
		 * ACLEXPR_OPCFGX_STATE0_LVALUE_VIEW: a compound assignment
		 * through this l-value stores through that view. */
		struct {
			aclspv_id_t	m_reg;
		} m_view;

		/** branch-mode `c ? t : f`: the result temp register and the three
		 * labels, valid under ACLEXPR_OPCFGX_STATE0_COND_BRANCH. */
		struct {
			aclspv_id_t	m_reg;
			aclspv_id_t	m_id_true;
			aclspv_id_t	m_id_false;
			aclspv_id_t	m_id_merge;
		} m_cond;

		/** the vector element a vector-subscript l-value read named
		 * (`v[i]`), valid under
		 * ACLEXPR_OPCFGX_STATE0_LVALUE_VEC_ELM. a vector is a value with no
		 * address, so a compound assignment through this l-value is a
		 * read-modify-write of the whole vector: m_vec is the vector value
		 * the read extracted from, m_idx the element index value id, m_ty
		 * the vector's own type id, and m_reg the base register the rebuilt
		 * vector is stored back to. */
		struct {
			aclspv_id_t	m_reg;
			aclspv_id_t	m_idx;
			aclspv_id_t	m_vec;
			aclspv_id_t	m_ty;
		} m_vecelm;

		/** the matrix column a matrix-column l-value read named
		 * (`m.m_col[i]`), valid under
		 * ACLEXPR_OPCFGX_STATE0_LVALUE_MAT_COL. like a vector element, a
		 * matrix is a value with no address, so a compound assignment
		 * through this l-value is a read-modify-write of the whole matrix:
		 * m_reg is the matrix variable's register, m_idx the column index,
		 * m_mat the matrix value the read extracted from and m_ty the
		 * matrix's own type id. */
		struct {
			aclspv_id_t	m_reg;
			aclspv_id_t	m_idx;
			aclspv_id_t	m_mat;
			aclspv_id_t	m_ty;
		} m_matcol;
	} m_extra;
} aclexpr_opbincfg_extra;

enum ACLEXPR_OPCFGX_STATE0_ {
	ACLEXPR_OPCFGX_STATE0_VAL_NO_NEED	= 0x1,
	/** `&a[i]` — this subscript is the operand of an address-of, so its
	 * result is the element's address, not a load of the element.
	 *
	 * the visit lane sets it on the subscript scale's own extra[0] on the way
	 * down, and the subscript carve re-sets it on the extra it hands back, so
	 * it reaches the address carve riding PRV_EXTRA — by which point
	 * extra[0].m_cursor has been rewritten by the cascade to name the ARRAY,
	 * and is of no use to tell the two apart. */
	ACLEXPR_OPCFGX_STATE0_ADDR_OF_ELM	= 0x2,
	/** this l-value is a view-rooted l-value (`*p`, `p->m`, `(*p).m`,
	 * `a[i]`): m_extra.m_view.m_reg is valid and names the view register. a
	 * compound assignment through this l-value stores through the view
	 * (aclcur_store_reg), not through a re-derived pointer. */
	ACLEXPR_OPCFGX_STATE0_LVALUE_VIEW	= 0x4,
	/** this l-value is a vector element (`v[i]`): a vector is a value with
	 * no address, so m_extra.m_vecelm is valid, and a compound assignment
	 * through this l-value is a read-modify-write of the whole vector
	 * (OpVectorInsertDynamic + store) rather than a store through a view. */
	ACLEXPR_OPCFGX_STATE0_LVALUE_VEC_ELM	= 0x8,

	/** this expression has an observable side effect.
	 *
	 * purity is the DEFAULT: the bit is clear when the expression has no
	 * side effect, and is set only by stores, compound assignments,
	 * increments/decrements, and calls. propagation is therefore OR, not
	 * AND: any impure operand makes the result impure. */
	ACLEXPR_OPCFGX_STATE0_NOPURE		= 0x10,

	/** this ternary was lowered to the branch/phi lane because at least
	 * one arm has a side effect. the condition extra's m_extra.m_cond
	 * holds the temp register and labels. */
	ACLEXPR_OPCFGX_STATE0_COND_BRANCH	= 0x20,

	/** this call scale carries a callee cursor in its extra[c_num] slot and
	 * must be inlined rather than emitted as OpFunctionCall. */
	ACLEXPR_OPCFGX_STATE0_INLINE_CALL	= 0x40,

	/** this l-value is a matrix column (`m.m_col[i]`): m_extra.m_matcol is
	 * valid, and a compound assignment through it is a read-modify-write of
	 * the whole matrix (OpCompositeInsert + store). */
	ACLEXPR_OPCFGX_STATE0_LVALUE_MAT_COL	= 0x80,

	/** the matrix column above was read at a RUNTIME index: `m_matcol.m_idx`
	 * is that index's id rather than an immediate, so the store-back reaches
	 * the column through an access chain in the matrix's storage instead of
	 * rebuilding the value with `OpCompositeInsert`. */
	ACLEXPR_OPCFGX_STATE0_LVALUE_MAT_COL_DYN	= 0x100
};

/**
 * @brief type alias for `enum UTIL_OPBIN2_`
 * */
typedef aclspv_wrd_t aclexpr_opbin2_t;

#endif
