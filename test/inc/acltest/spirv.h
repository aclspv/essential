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

#ifndef	acltest_spirv_h
#define	acltest_spirv_h

#include <aclspv.h>

/** opcodes this checker understands. */
enum ACLTEST_SPV_OP_ {
	ACLTEST_SPV_OP_EXT_INST			= 12,
	ACLTEST_SPV_OP_CAPABILITY		= 17,
	ACLTEST_SPV_OP_TYPE_INT			= 21,
	ACLTEST_SPV_OP_TYPE_FLOAT		= 22,
	ACLTEST_SPV_OP_TYPE_STRUCT		= 30,
	ACLTEST_SPV_OP_FUNCTION			= 54,
	ACLTEST_SPV_OP_FUNCTION_CALL		= 57,
	ACLTEST_SPV_OP_VARIABLE			= 59,
	ACLTEST_SPV_OP_STORE			= 62,
	ACLTEST_SPV_OP_DECORATE			= 71,
	ACLTEST_SPV_OP_VECTOR_SHUFFLE		= 79,
	ACLTEST_SPV_OP_I_ADD			= 128,
	ACLTEST_SPV_OP_I_MUL			= 132,
	ACLTEST_SPV_OP_LOGICAL_NOT		= 168,
	ACLTEST_SPV_OP_SELECT			= 169,
	ACLTEST_SPV_OP_I_EQUAL			= 170,
	ACLTEST_SPV_OP_F_ORD_EQUAL		= 180,
	ACLTEST_SPV_OP_NOT			= 200,
	ACLTEST_SPV_OP_LOGICAL_OR		= 166,
	ACLTEST_SPV_OP_LOGICAL_AND		= 167,
	ACLTEST_SPV_OP_PHI			= 245,
	ACLTEST_SPV_OP_LOOP_MERGE		= 246,
	ACLTEST_SPV_OP_SELECTION_MERGE		= 247,
	ACLTEST_SPV_OP_LABEL			= 248,
	ACLTEST_SPV_OP_BRANCH			= 249,
	ACLTEST_SPV_OP_BRANCH_CONDITIONAL	= 250,
	ACLTEST_SPV_OP_SWITCH			= 251,
	ACLTEST_SPV_OP_UNREACHABLE		= 255
};

/** the GLSL.std.450 instruction numbers this checker counts. */
enum ACLTEST_GLSL_ {
	ACLTEST_GLSL_ROUND		= 1,
	ACLTEST_GLSL_ROUND_EVEN		= 2,
	ACLTEST_GLSL_TRUNC		= 3,
	ACLTEST_GLSL_FABS		= 4,
	ACLTEST_GLSL_FLOOR		= 8,
	ACLTEST_GLSL_CEIL		= 9,
	ACLTEST_GLSL_SIN		= 13,
	ACLTEST_GLSL_COS		= 14,
	ACLTEST_GLSL_TAN		= 15,
	ACLTEST_GLSL_ASIN		= 16,
	ACLTEST_GLSL_ACOS		= 17,
	ACLTEST_GLSL_ATAN		= 18,
	ACLTEST_GLSL_SINH		= 19,
	ACLTEST_GLSL_COSH		= 20,
	ACLTEST_GLSL_TANH		= 21,
	ACLTEST_GLSL_ASINH		= 22,
	ACLTEST_GLSL_ACOSH		= 23,
	ACLTEST_GLSL_ATANH		= 24,
	ACLTEST_GLSL_ATAN2		= 25,
	ACLTEST_GLSL_POW		= 26,
	ACLTEST_GLSL_EXP		= 27,
	ACLTEST_GLSL_LOG		= 28,
	ACLTEST_GLSL_EXP2		= 29,
	ACLTEST_GLSL_LOG2		= 30,
	ACLTEST_GLSL_SQRT		= 31,
	ACLTEST_GLSL_MODF		= 35,
	ACLTEST_GLSL_FMIN		= 37,
	ACLTEST_GLSL_FMAX		= 40,
	ACLTEST_GLSL_FMA		= 50,
	ACLTEST_GLSL_FREXP		= 51,
	ACLTEST_GLSL_SMOOTHSTEP		= 49,
	ACLTEST_GLSL_LDEXP		= 53,
	ACLTEST_GLSL_NMIN		= 79,
	ACLTEST_GLSL_NMAX		= 80
};

/** core SPIR-V opcodes this checker counts by number. */
enum ACLTEST_SPV_DERIV_ {
	ACLTEST_SPV_OP_DPDX		= 207,
	ACLTEST_SPV_OP_DPDY		= 208,
	ACLTEST_SPV_OP_FWIDTH		= 209,
	ACLTEST_SPV_OP_DPDX_FINE	= 210,
	ACLTEST_SPV_OP_DPDY_FINE	= 211,
	ACLTEST_SPV_OP_FWIDTH_FINE	= 212,
	ACLTEST_SPV_OP_DPDX_COARSE	= 213,
	ACLTEST_SPV_OP_DPDY_COARSE	= 214,
	ACLTEST_SPV_OP_FWIDTH_COARSE	= 215
};

/** `OpFunction` control bits (FunctionControl). */
enum ACLTEST_SPV_FNCTRL_ {
	ACLTEST_SPV_FNCTRL_NONE		= 0x0,
	ACLTEST_SPV_FNCTRL_INLINE	= 0x1,
	ACLTEST_SPV_FNCTRL_DONT_INLINE	= 0x2,
	ACLTEST_SPV_FNCTRL_PURE		= 0x4,
	ACLTEST_SPV_FNCTRL_CONST	= 0x8
};

typedef struct {
	unsigned	m_num_inst;
	unsigned	m_num_lbl;
	unsigned	m_num_br;
	unsigned	m_num_brc;
	unsigned	m_num_switch;
	unsigned	m_num_selmerge;
	unsigned	m_num_loopmerge;
	unsigned	m_num_phi;
	unsigned	m_num_land;
	unsigned	m_num_lor;
	unsigned	m_num_extinst;
	unsigned	m_num_sin;
	unsigned	m_num_cos;
	unsigned	m_num_tan;
	unsigned	m_num_floor;
	unsigned	m_num_select;
	unsigned	m_num_shuffle;
	unsigned	m_num_lnot;
	unsigned	m_num_bnot;
	unsigned	m_num_ieq;
	unsigned	m_num_feq;
	unsigned	m_num_store;
	unsigned	m_num_iadd;
	unsigned	m_num_imul;

	/** every merge / branch target names a defined OpLabel. */
	int		m_targets_ok;
} acltest_spirv_stats;

/** number of instructions with opcode `c_op`. */
ae2f_unused static unsigned acltest_spirv_count_op(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		unsigned		c_op
		) {
	aclspv_wrdcount_t i = 5;
	unsigned n = 0;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			break;

		if((unsigned)(rd[i] & 0xffff) == c_op)
			++n;

		i += wc;
	}

	return n;
}

/** number of OpExtInst instructions naming GLSL.std.450 instruction
 * `c_inst`.
 *
 * OpExtInst layout is [op][type][result][set][instruction][operand...]. */
ae2f_unused static unsigned acltest_spirv_count_extinst(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		unsigned		c_inst
		) {
	aclspv_wrdcount_t i = 5;
	unsigned n = 0;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			break;

		if((unsigned)(rd[i] & 0xffff) == ACLTEST_SPV_OP_EXT_INST
				&& wc >= 6
				&& (unsigned)rd[i + 4] == c_inst)
			++n;

		i += wc;
	}

	return n;
}

/** true when the module carries `c_cap` in an OpCapability.
 *
 * OpCapability layout is [op][capability]. */
ae2f_unused static int acltest_spirv_has_capability(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		unsigned		c_cap
		) {
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return 0;

		if((unsigned)(rd[i] & 0xffff) == ACLTEST_SPV_OP_CAPABILITY
				&& wc >= 2 && (unsigned)rd[i + 1] == c_cap)
			return 1;

		i += wc;
	}

	return 0;
}

/** true when the module declares an integer type of `c_width` bits with the
 * given signedness.
 *
 * OpTypeInt layout is [op][result][width][signedness]. */
ae2f_unused static int acltest_spirv_has_type_int(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		unsigned		c_width,
		unsigned		c_signed
		) {
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return 0;

		if((unsigned)(rd[i] & 0xffff) == ACLTEST_SPV_OP_TYPE_INT
				&& wc >= 4
				&& (unsigned)rd[i + 2] == c_width
				&& (unsigned)rd[i + 3] == c_signed)
			return 1;

		i += wc;
	}

	return 0;
}

/** true when the module declares a floating-point type of `c_width` bits.
 *
 * OpTypeFloat layout is [op][result][width] (an optional encoding word may
 * follow for the narrow encodings; it is not inspected here). */
ae2f_unused static int acltest_spirv_has_type_float(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		unsigned		c_width
		) {
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return 0;

		if((unsigned)(rd[i] & 0xffff) == ACLTEST_SPV_OP_TYPE_FLOAT
				&& wc >= 3 && (unsigned)rd[i + 2] == c_width)
			return 1;

		i += wc;
	}

	return 0;
}

/** number of OpVariable instructions whose storage class is
 * `c_storage_class`.
 *
 * OpVariable layout is [op][result type][result id][storage class]. */
ae2f_unused static unsigned acltest_spirv_count_var_in(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		aclspv_wrd_t		c_storage_class
		) {
	aclspv_wrdcount_t i = 5;
	unsigned n = 0;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			break;

		if((unsigned)(rd[i] & 0xffff) == ACLTEST_SPV_OP_VARIABLE
				&& wc >= 4
				&& rd[i + 3] == c_storage_class)
			++n;

		i += wc;
	}

	return n;
}

/** true when `c_id` is the result id of an OpLabel. */
static int s_acltest_spirv_has_lbl(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		aclspv_wrd_t		c_id
		) {
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);
		const unsigned op = (unsigned)(rd[i] & 0xffff);

		if(!wc || i + wc > c)
			return 0;

		if(op == ACLTEST_SPV_OP_LABEL && wc >= 2 && rd[i + 1] == c_id)
			return 1;

		i += wc;
	}

	return 0;
}

/**
 * walk the instruction stream and fill `r`.
 *
 * returns
 * :  0	well formed
 * : -1	null argument / too short
 * : -2	bad magic
 * : -3	truncated instruction
 * */
static int acltest_spirv_scan(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		acltest_spirv_stats*	r
		) {
	aclspv_wrdcount_t i;

	if(!rd || !r || c < 5)
		return -1;

	if(rd[0] != (aclspv_wrd_t)0x07230203u)
		return -2;

	r->m_num_inst		= 0;
	r->m_num_lbl		= 0;
	r->m_num_br		= 0;
	r->m_num_brc		= 0;
	r->m_num_switch		= 0;
	r->m_num_selmerge	= 0;
	r->m_num_loopmerge	= 0;
	r->m_num_phi		= 0;
	r->m_num_land		= 0;
	r->m_num_lor		= 0;
	r->m_num_extinst	= 0;
	r->m_num_sin		= 0;
	r->m_num_cos		= 0;
	r->m_num_tan		= 0;
	r->m_num_floor	= 0;
	r->m_num_select		= 0;
	r->m_num_shuffle	= 0;
	r->m_num_lnot		= 0;
	r->m_num_bnot		= 0;
	r->m_num_ieq		= 0;
	r->m_num_feq		= 0;
	r->m_num_store		= 0;
	r->m_num_iadd		= 0;
	r->m_num_imul		= 0;
	r->m_targets_ok		= 1;

	for(i = 5; i < c; ) {
		const unsigned		wc = (unsigned)(rd[i] >> 16);
		const unsigned		op = (unsigned)(rd[i] & 0xffff);

		if(!wc || i + wc > c)
			return -3;

		++r->m_num_inst;

		switch(op) {
			case ACLTEST_SPV_OP_LABEL:
				++r->m_num_lbl;
				break;

			case ACLTEST_SPV_OP_PHI:
				++r->m_num_phi;
				break;

			case ACLTEST_SPV_OP_LOGICAL_AND:
				++r->m_num_land;
				break;

			case ACLTEST_SPV_OP_LOGICAL_OR:
				++r->m_num_lor;
				break;

			case ACLTEST_SPV_OP_SELECT:
				++r->m_num_select;
				break;

			case ACLTEST_SPV_OP_VECTOR_SHUFFLE:
				++r->m_num_shuffle;
				break;

			case ACLTEST_SPV_OP_LOGICAL_NOT:
				++r->m_num_lnot;
				break;

			case ACLTEST_SPV_OP_I_EQUAL:
				++r->m_num_ieq;
				break;

			case ACLTEST_SPV_OP_F_ORD_EQUAL:
				++r->m_num_feq;
				break;

			case ACLTEST_SPV_OP_NOT:
				++r->m_num_bnot;
				break;

			case ACLTEST_SPV_OP_STORE:
				++r->m_num_store;
				break;

			case ACLTEST_SPV_OP_I_ADD:
				++r->m_num_iadd;
				break;

			case ACLTEST_SPV_OP_I_MUL:
				++r->m_num_imul;
				break;

			case ACLTEST_SPV_OP_EXT_INST:
				++r->m_num_extinst;
				/** [op][type][result][set][instruction][operand...]
				 * 13 = Sin, 14 = Cos, 15 = Tan, 8 = Floor */
				if(wc >= 6) {
					switch(rd[i + 4]) {
						case 13: ++r->m_num_sin; break;
						case 14: ++r->m_num_cos; break;
						case 15: ++r->m_num_tan; break;
						case 8:  ++r->m_num_floor; break;
						default: break;
					}
				}
				break;

			case ACLTEST_SPV_OP_BRANCH:
				++r->m_num_br;
				if(wc < 2 || !s_acltest_spirv_has_lbl(rd, c, rd[i + 1]))
					r->m_targets_ok = 0;
				break;

			case ACLTEST_SPV_OP_BRANCH_CONDITIONAL:
				/** [condition][true][false] */
				++r->m_num_brc;
				if(wc < 4
						|| !s_acltest_spirv_has_lbl(rd, c, rd[i + 2])
						|| !s_acltest_spirv_has_lbl(rd, c, rd[i + 3]))
					r->m_targets_ok = 0;
				break;

			case ACLTEST_SPV_OP_SWITCH:
				/** [selector][default][literal,label]...
				 * this scanner assumes one-word literals (a 32-bit or
				 * narrower selector); the compile tests use int. */
				++r->m_num_switch;
				if(wc < 3 || !s_acltest_spirv_has_lbl(rd, c, rd[i + 2]))
					r->m_targets_ok = 0;
				else {
					unsigned k;
					for(k = 3; k + 1 < wc; k += 2)
						if(!s_acltest_spirv_has_lbl(rd, c, rd[i + k + 1]))
							r->m_targets_ok = 0;
				}
				break;

			case ACLTEST_SPV_OP_SELECTION_MERGE:
				++r->m_num_selmerge;
				if(wc < 2 || !s_acltest_spirv_has_lbl(rd, c, rd[i + 1]))
					r->m_targets_ok = 0;
				break;

			case ACLTEST_SPV_OP_LOOP_MERGE:
				++r->m_num_loopmerge;
				if(wc < 3
						|| !s_acltest_spirv_has_lbl(rd, c, rd[i + 1])
						|| !s_acltest_spirv_has_lbl(rd, c, rd[i + 2]))
					r->m_targets_ok = 0;
				break;

			default:
				break;
		}

		i += wc;
	}

	return 0;
}

#endif
