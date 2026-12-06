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

#ifndef	aclscan_scan_h
#define	aclscan_scan_h

#include <aclspv.h>
#include <aclctx/err.h>
#include <acldiag/loc.h>
#include <ae2f/cc/inline.h>
#include <ae2f/c90/stdbool.h>

#include <stddef.h>

#include <.ae2f/xscanf/flush.h>
#include <.ae2f/xscanf/match-str-ltrl.h>
#include <.ae2f/xscanf/match-str.h>
#include <.ae2f/xscanf/parse-char.h>
#include <.ae2f/xscanf/parse-uint.h>
#include <ae2f/xscanf/uint/flag0.h>

#include <.aclspv/scan/gets.h>

typedef enum {
	ACLSCAN_OK = 0,
	ACLSCAN_NOMATCH,
	ACLSCAN_MALFORMED
} aclscan_result_t;

/** match a leading tag, allowing surrounding whitespace, and classify the
 * character after the tag:
 *
 * - `(` / whitespace / end -> OK; the parser validates the argument shape.
 * - letter, digit, `_` -> NOMATCH; it may be a longer tag such as
 *   `aclspv_wrkgroup_size_id` or `aclspv_mat_coop_transpose`.
 * - other punctuation -> MALFORMED; no tag can continue with it.
 * */
ae2f_inline_f static aclscan_result_t aclscan_tag_prefix(
		const char* const	rd,
		aclspv_wrd_t		c_num,
		const char* const	tag,
		aclspv_wrd_t		c_tag_num
		) {
	size_t	i = 0;
	size_t	j = 0;

	while(i < (size_t)c_num
			&& (rd[i] == ' ' || rd[i] == '\t' || rd[i] == '\r' || rd[i] == '\n'))
		++i;

	while(j < (size_t)c_tag_num && i < (size_t)c_num && rd[i] == tag[j]) {
		++i;
		++j;
	}

	if(j < (size_t)c_tag_num)
		return ACLSCAN_NOMATCH;

	if(i < (size_t)c_num) {
		const char c = rd[i];

		if(c == '(' || c == ' ' || c == '\t' || c == '\r' || c == '\n')
			return ACLSCAN_OK;

		/** a letter, digit or underscore may start a longer tag:
		 * `aclspv_wrkgroup_size` must not claim `aclspv_wrkgroup_size_id`,
		 * and `aclspv_mat_coop` must not claim its `_transpose` sibling. */
		if((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
				|| (c >= '0' && c <= '9') || c == '_')
			return ACLSCAN_NOMATCH;

		/** other punctuation cannot continue a tag, so this one matched
		 * the tag and then broke its argument shape. */
		return ACLSCAN_MALFORMED;
	}

	return ACLSCAN_OK;
}

/** report a malformed annotation at its cursor, attach its removal fix, then
 * raise REJECT. */
ae2f_inline_f static void aclscan_malformed(
		h_aclspv_ctx_t	h_ctx,
		CXCursor	c_cur
		) {
	if(!h_ctx)
		return;

	if(h_ctx->m_diag) {
		aclspv_diagelm_idx_t	idx;
		aclspv_diag_edit_seed_t	edit;
		aclspv_diag_fix_seed_t	fixseed;

		idx = acldiag_push_cursor(h_ctx->m_diag
				, c_cur
				, ACLSPV_DIAG_CLASS_REJECT
				, ACLSPV_DIAG_SEVERITY_ERR
				, ACLSPV_DIAG_CODE_MALFORMED_ANNOTATION
				, (aclspv_diagelm_idx_t)0xFFFFFFFFu
				, "the annotation does not match the expected form"
				, (aclspv_wrd_t)(sizeof(
						"the annotation does not match the expected form") - 1u));

		if(idx != (aclspv_diagelm_idx_t)0xFFFFFFFFu
				&& !acldiag_edit_remove_cursor(c_cur, &edit)) {
			fixseed.m_kind = ACLSPV_DIAG_FIX_REMOVE_ANNOTATION;
			fixseed.m_preferred = 1;

			(void)aclspv_diag_pushfix(h_ctx->m_diag
					, idx
					, &fixseed
					, &edit
					, 1);
		}
	}

	_aclctx_err(h_ctx, ACLSPV_COMPILE_REJECT);
}

/** prefix match for the `_at` entry points. a malformed boundary is reported
 * here so every caller gets the same cursor record and removal fix. */
ae2f_inline_f static aclscan_result_t aclscan_tag_prefix_at(
		h_aclspv_ctx_t		h_ctx,
		CXCursor		c_cur,
		const char* const	rd_inp,
		aclspv_wrd_t		c_num_inp,
		const char* const	rd_tag,
		aclspv_wrd_t		c_num_tag
		) {
	const aclscan_result_t P = aclscan_tag_prefix(
			rd_inp, c_num_inp, rd_tag, c_num_tag);

	if(P == ACLSCAN_MALFORMED)
		aclscan_malformed(h_ctx, c_cur);

	return P;
}

/** parse `tag ( %u [, %u ...] )` into `wr[0, c_num_out)`.
 *
 * returns 1 on failure. `wr` is written only on success. */
ae2f_inline_f static aclspv_bool_t aclscan_tag_u32n(
		const char* const	rd_inp,
		aclspv_wrd_t		c_num_inp,
		const char* const	rd_tag,
		aclspv_wrd_t		c_num_tag,
		aclspv_wrd_t* const	wr,
		aclspv_wrd_t		c_num_out
		) {
	struct aclscan_str_in	an;
	ae2f_bool		err = 0;
	char			tail = 0;
	ae2f_bool		negative;
	aclspv_wrd_t		i;

	enum {
		flags =
			(unsigned)0u
			| (unsigned)AE2F_XSCANF_UINT_FLAG0_BIN
			| (unsigned)AE2F_XSCANF_UINT_FLAG0_DECIMAL
			| (unsigned)AE2F_XSCANF_UINT_FLAG0_HEX
			| (unsigned)AE2F_XSCANF_UINT_FLAG0_LOWER
			| (unsigned)AE2F_XSCANF_UINT_FLAG0_OCT
			| (unsigned)AE2F_XSCANF_UINT_FLAG0_UPPER
	};

	ae2f_unused unsigned flagret;

	an.m_p = rd_inp;
	an.m_num = (size_t)c_num_inp;
	an.m_off = 0;

	_ae2f_xscanf_match_flush(ACL, char, size_t
			, " \t\r\n", (size_t)4
			, err, tail
			, an, c_num_inp, an.m_off
			, _aclscan_str_in_gets);
	_ae2f_xscanf_match_str(ACL, char, size_t
			, rd_tag, c_num_tag
			, err, tail
			, an, c_num_inp, an.m_off
			, _aclscan_str_in_gets);
	_ae2f_xscanf_match_flush(ACL, char, size_t
			, " \t\r\n", (size_t)4
			, err, tail
			, an, c_num_inp, an.m_off
			, _aclscan_str_in_gets);
	_ae2f_xscanf_match_str_ltrl(ACL, char, size_t
			, "(", (size_t)1
			, err, tail
			, an, c_num_inp, an.m_off
			, _aclscan_str_in_gets);

	for(i = 0; i < c_num_out; ++i) {
		_ae2f_xscanf_match_flush(ACL, char, size_t
				, " \t\r\n", (size_t)4
				, err, tail
				, an, c_num_inp, an.m_off
				, _aclscan_str_in_gets);
		negative = 0;
		if(tail == '-') {
			negative = 1;
			tail = 0;
		}

		wr[i] = 0;
		_ae2f_xscanf_parse_uint(ACL, char, size_t, aclspv_wrd_t, unsigned
				, wr[i], err, tail
				, an, c_num_inp, an.m_off
				, flags, flagret
				, _aclscan_str_in_gets);

		if(negative)
			wr[i] = (aclspv_wrd_t)((aclspv_wrd_t)0u - wr[i]);
		_ae2f_xscanf_match_flush(ACL, char, size_t
				, " \t\r\n", (size_t)4
				, err, tail
				, an, c_num_inp, an.m_off
				, _aclscan_str_in_gets);

		if(i + 1u < c_num_out)
			_ae2f_xscanf_match_str_ltrl(ACL, char, size_t
					, ",", (size_t)1
					, err, tail
					, an, c_num_inp, an.m_off
					, _aclscan_str_in_gets);
	}

	_ae2f_xscanf_match_str_ltrl(ACL, char, size_t
			, ")", (size_t)1
			, err, tail
			, an, c_num_inp, an.m_off
			, _aclscan_str_in_gets);
	_ae2f_xscanf_match_flush(ACL, char, size_t
			, " \t\r\n", (size_t)4
			, err, tail
			, an, c_num_inp, an.m_off
			, _aclscan_str_in_gets);
	if(tail) err = 1;

	return (aclspv_bool_t)ae2f_expected_not_strict(err);
}

/** parse one `tag ( %lu )` into an `aclspv_wrd2_t`. */
ae2f_inline_f static aclspv_bool_t aclscan_tag_u64(
		const char* const	rd_inp,
		aclspv_wrd_t		c_num_inp,
		const char* const	rd_tag,
		aclspv_wrd_t		c_num_tag,
		aclspv_wrd2_t* const	wr
		) {
	struct aclscan_str_in	an;
	ae2f_bool		err = 0;
	char			tail = 0;
	ae2f_bool		negative = 0;

	enum {
		flags =
			(unsigned)0u
			| (unsigned)AE2F_XSCANF_UINT_FLAG0_BIN
			| (unsigned)AE2F_XSCANF_UINT_FLAG0_DECIMAL
			| (unsigned)AE2F_XSCANF_UINT_FLAG0_HEX
			| (unsigned)AE2F_XSCANF_UINT_FLAG0_LOWER
			| (unsigned)AE2F_XSCANF_UINT_FLAG0_OCT
			| (unsigned)AE2F_XSCANF_UINT_FLAG0_UPPER
	};

	ae2f_unused unsigned flagret;

	an.m_p = rd_inp;
	an.m_num = (size_t)c_num_inp;
	an.m_off = 0;

	_ae2f_xscanf_match_flush(ACL, char, size_t
			, " \t\r\n", (size_t)4
			, err, tail
			, an, c_num_inp, an.m_off
			, _aclscan_str_in_gets);
	_ae2f_xscanf_match_str(ACL, char, size_t
			, rd_tag, c_num_tag
			, err, tail
			, an, c_num_inp, an.m_off
			, _aclscan_str_in_gets);
	_ae2f_xscanf_match_flush(ACL, char, size_t
			, " \t\r\n", (size_t)4
			, err, tail
			, an, c_num_inp, an.m_off
			, _aclscan_str_in_gets);
	_ae2f_xscanf_match_str_ltrl(ACL, char, size_t
			, "(", (size_t)1
			, err, tail
			, an, c_num_inp, an.m_off
			, _aclscan_str_in_gets);
	_ae2f_xscanf_match_flush(ACL, char, size_t
			, " \t\r\n", (size_t)4
			, err, tail
			, an, c_num_inp, an.m_off
			, _aclscan_str_in_gets);
	if(tail == '-') {
		negative = 1;
		tail = 0;
	}

	*wr = 0;
	_ae2f_xscanf_parse_uint(ACL, char, size_t, aclspv_wrd2_t, unsigned
			, *wr, err, tail
			, an, c_num_inp, an.m_off
			, flags, flagret
			, _aclscan_str_in_gets);

	if(negative)
		*wr = (aclspv_wrd2_t)((aclspv_wrd2_t)0u - *wr);
	_ae2f_xscanf_match_flush(ACL, char, size_t
			, " \t\r\n", (size_t)4
			, err, tail
			, an, c_num_inp, an.m_off
			, _aclscan_str_in_gets);
	_ae2f_xscanf_match_str_ltrl(ACL, char, size_t
			, ")", (size_t)1
			, err, tail
			, an, c_num_inp, an.m_off
			, _aclscan_str_in_gets);
	_ae2f_xscanf_match_flush(ACL, char, size_t
			, " \t\r\n", (size_t)4
			, err, tail
			, an, c_num_inp, an.m_off
			, _aclscan_str_in_gets);
	if(tail) err = 1;

	return (aclspv_bool_t)ae2f_expected_not_strict(err);
}

/** parse `tag ( %c%u [, %c%u ...] )` into wrd/marker arrays.
 *
 * every operand MUST carry its marker character; bare integers are not
 * accepted. the marker is returned in `rd_mark[i]`. */
ae2f_inline_f static aclspv_bool_t aclscan_tag_u32_marked_n(
		const char* const	rd_inp,
		aclspv_wrd_t		c_num_inp,
		const char* const	rd_tag,
		aclspv_wrd_t		c_num_tag,
		aclspv_wrd_t*		wr,
		char*			rd_mark,
		aclspv_wrd_t		c_num_out
		) {
	struct aclscan_str_in	an;
	ae2f_bool		err = 0;
	char			tail = 0;
	aclspv_wrd_t		i;

	enum {
		flags =
			(unsigned)0u
			| (unsigned)AE2F_XSCANF_UINT_FLAG0_BIN
			| (unsigned)AE2F_XSCANF_UINT_FLAG0_DECIMAL
			| (unsigned)AE2F_XSCANF_UINT_FLAG0_HEX
			| (unsigned)AE2F_XSCANF_UINT_FLAG0_LOWER
			| (unsigned)AE2F_XSCANF_UINT_FLAG0_OCT
			| (unsigned)AE2F_XSCANF_UINT_FLAG0_UPPER
	};

	ae2f_unused unsigned flagret;

	an.m_p = rd_inp;
	an.m_num = (size_t)c_num_inp;
	an.m_off = 0;

	_ae2f_xscanf_match_flush(ACL, char, size_t
			, " \t\r\n", (size_t)4
			, err, tail
			, an, c_num_inp, an.m_off
			, _aclscan_str_in_gets);
	_ae2f_xscanf_match_str(ACL, char, size_t
			, rd_tag, c_num_tag
			, err, tail
			, an, c_num_inp, an.m_off
			, _aclscan_str_in_gets);
	_ae2f_xscanf_match_flush(ACL, char, size_t
			, " \t\r\n", (size_t)4
			, err, tail
			, an, c_num_inp, an.m_off
			, _aclscan_str_in_gets);
	_ae2f_xscanf_match_str_ltrl(ACL, char, size_t
			, "(", (size_t)1
			, err, tail
			, an, c_num_inp, an.m_off
			, _aclscan_str_in_gets);

	for(i = 0; i < c_num_out; ++i) {
		_ae2f_xscanf_match_flush(ACL, char, size_t
				, " \t\r\n", (size_t)4
				, err, tail
				, an, c_num_inp, an.m_off
				, _aclscan_str_in_gets);
		_ae2f_xscanf_parse_char(ACL, char, size_t
				, rd_mark[i], err, tail
				, an, c_num_inp, an.m_off
				, _aclscan_str_in_gets);

		wr[i] = 0;
		_ae2f_xscanf_parse_uint(ACL, char, size_t, aclspv_wrd_t, unsigned
				, wr[i], err, tail
				, an, c_num_inp, an.m_off
				, flags, flagret
				, _aclscan_str_in_gets);
		_ae2f_xscanf_match_flush(ACL, char, size_t
				, " \t\r\n", (size_t)4
				, err, tail
				, an, c_num_inp, an.m_off
				, _aclscan_str_in_gets);

		if(i + 1u < c_num_out)
			_ae2f_xscanf_match_str_ltrl(ACL, char, size_t
					, ",", (size_t)1
					, err, tail
					, an, c_num_inp, an.m_off
					, _aclscan_str_in_gets);
	}

	_ae2f_xscanf_match_str_ltrl(ACL, char, size_t
			, ")", (size_t)1
			, err, tail
			, an, c_num_inp, an.m_off
			, _aclscan_str_in_gets);
	_ae2f_xscanf_match_flush(ACL, char, size_t
			, " \t\r\n", (size_t)4
			, err, tail
			, an, c_num_inp, an.m_off
			, _aclscan_str_in_gets);
	if(tail) err = 1;

	return (aclspv_bool_t)ae2f_expected_not_strict(err);
}

/** parse `tag ( %lu [, %c%lu ...] )` into wrd2/marker arrays.
 *
 * every marked operand MUST carry its marker character; bare integers are
 * not accepted. the marker is returned in `rd_mark[i]`. */
ae2f_inline_f static aclspv_bool_t aclscan_tag_u64_marked_n(
		const char* const	rd_inp,
		aclspv_wrd_t		c_num_inp,
		const char* const	rd_tag,
		aclspv_wrd_t		c_num_tag,
		aclspv_wrd2_t* const	wr_op,
		aclspv_wrd2_t*		wr,
		char*			rd_mark,
		aclspv_wrd_t		c_num_out
		) {
	struct aclscan_str_in	an;
	ae2f_bool		err = 0;
	char			tail = 0;
	aclspv_wrd_t		i;

	enum {
		flags =
			(unsigned)0u
			| (unsigned)AE2F_XSCANF_UINT_FLAG0_BIN
			| (unsigned)AE2F_XSCANF_UINT_FLAG0_DECIMAL
			| (unsigned)AE2F_XSCANF_UINT_FLAG0_HEX
			| (unsigned)AE2F_XSCANF_UINT_FLAG0_LOWER
			| (unsigned)AE2F_XSCANF_UINT_FLAG0_OCT
			| (unsigned)AE2F_XSCANF_UINT_FLAG0_UPPER
	};

	ae2f_unused unsigned flagret;

	an.m_p = rd_inp;
	an.m_num = (size_t)c_num_inp;
	an.m_off = 0;

	_ae2f_xscanf_match_flush(ACL, char, size_t
			, " \t\r\n", (size_t)4
			, err, tail
			, an, c_num_inp, an.m_off
			, _aclscan_str_in_gets);
	_ae2f_xscanf_match_str(ACL, char, size_t
			, rd_tag, c_num_tag
			, err, tail
			, an, c_num_inp, an.m_off
			, _aclscan_str_in_gets);
	_ae2f_xscanf_match_flush(ACL, char, size_t
			, " \t\r\n", (size_t)4
			, err, tail
			, an, c_num_inp, an.m_off
			, _aclscan_str_in_gets);
	_ae2f_xscanf_match_str_ltrl(ACL, char, size_t
			, "(", (size_t)1
			, err, tail
			, an, c_num_inp, an.m_off
			, _aclscan_str_in_gets);
	_ae2f_xscanf_match_flush(ACL, char, size_t
			, " \t\r\n", (size_t)4
			, err, tail
			, an, c_num_inp, an.m_off
			, _aclscan_str_in_gets);

	*wr_op = 0;
	_ae2f_xscanf_parse_uint(ACL, char, size_t, aclspv_wrd2_t, unsigned
			, *wr_op, err, tail
			, an, c_num_inp, an.m_off
			, flags, flagret
			, _aclscan_str_in_gets);
	_ae2f_xscanf_match_flush(ACL, char, size_t
			, " \t\r\n", (size_t)4
			, err, tail
			, an, c_num_inp, an.m_off
			, _aclscan_str_in_gets);

	if(c_num_out)
		_ae2f_xscanf_match_str_ltrl(ACL, char, size_t
				, ",", (size_t)1
				, err, tail
				, an, c_num_inp, an.m_off
				, _aclscan_str_in_gets);

	for(i = 0; i < c_num_out; ++i) {
		_ae2f_xscanf_match_flush(ACL, char, size_t
				, " \t\r\n", (size_t)4
				, err, tail
				, an, c_num_inp, an.m_off
				, _aclscan_str_in_gets);
		_ae2f_xscanf_parse_char(ACL, char, size_t
				, rd_mark[i], err, tail
				, an, c_num_inp, an.m_off
				, _aclscan_str_in_gets);

		wr[i] = 0;
		_ae2f_xscanf_parse_uint(ACL, char, size_t, aclspv_wrd2_t, unsigned
				, wr[i], err, tail
				, an, c_num_inp, an.m_off
				, flags, flagret
				, _aclscan_str_in_gets);
		_ae2f_xscanf_match_flush(ACL, char, size_t
				, " \t\r\n", (size_t)4
				, err, tail
				, an, c_num_inp, an.m_off
				, _aclscan_str_in_gets);

		if(i + 1u < c_num_out)
			_ae2f_xscanf_match_str_ltrl(ACL, char, size_t
					, ",", (size_t)1
					, err, tail
					, an, c_num_inp, an.m_off
					, _aclscan_str_in_gets);
	}

	_ae2f_xscanf_match_str_ltrl(ACL, char, size_t
			, ")", (size_t)1
			, err, tail
			, an, c_num_inp, an.m_off
			, _aclscan_str_in_gets);
	_ae2f_xscanf_match_flush(ACL, char, size_t
			, " \t\r\n", (size_t)4
			, err, tail
			, an, c_num_inp, an.m_off
			, _aclscan_str_in_gets);
	if(tail) err = 1;

	return (aclspv_bool_t)ae2f_expected_not_strict(err);
}

ae2f_inline_f static aclspv_bool_t aclscan_tag_u32(
		const char* const	rd_inp,
		aclspv_wrd_t		c_num_inp,
		const char* const	rd_tag,
		aclspv_wrd_t		c_num_tag,
		aclspv_wrd_t* const	wr
		) {
	return aclscan_tag_u32n(
			rd_inp, c_num_inp, rd_tag, c_num_tag, wr, (aclspv_wrd_t)1);
}

ae2f_inline_f static aclspv_bool_t aclscan_tag_u32x2(
		const char* const	rd_inp,
		aclspv_wrd_t		c_num_inp,
		const char* const	rd_tag,
		aclspv_wrd_t		c_num_tag,
		aclspv_wrd_t*		wr
		) {
	return aclscan_tag_u32n(
			rd_inp, c_num_inp, rd_tag, c_num_tag, wr, (aclspv_wrd_t)2);
}

ae2f_inline_f static aclspv_bool_t aclscan_tag_u32x3(
		const char* const	rd_inp,
		aclspv_wrd_t		c_num_inp,
		const char* const	rd_tag,
		aclspv_wrd_t		c_num_tag,
		aclspv_wrd_t*		wr
		) {
	return aclscan_tag_u32n(
			rd_inp, c_num_inp, rd_tag, c_num_tag, wr, (aclspv_wrd_t)3);
}

ae2f_inline_f static aclspv_bool_t aclscan_tag_u32x7(
		const char* const	rd_inp,
		aclspv_wrd_t		c_num_inp,
		const char* const	rd_tag,
		aclspv_wrd_t		c_num_tag,
		aclspv_wrd_t*		wr
		) {
	return aclscan_tag_u32n(
			rd_inp, c_num_inp, rd_tag, c_num_tag, wr, (aclspv_wrd_t)7);
}

ae2f_inline_f static aclscan_result_t aclscan_tag_u32_at(
		h_aclspv_ctx_t		h_ctx,
		CXCursor		c_cur,
		const char* const	rd_inp,
		aclspv_wrd_t		c_num_inp,
		const char* const	rd_tag,
		aclspv_wrd_t		c_num_tag,
		aclspv_wrd_t* const	wr
		) {
	const aclscan_result_t P = aclscan_tag_prefix_at(
			h_ctx, c_cur, rd_inp, c_num_inp, rd_tag, c_num_tag);

	if(P != ACLSCAN_OK)
		return P;

	if(aclscan_tag_u32(rd_inp, c_num_inp, rd_tag, c_num_tag, wr)) {
		aclscan_malformed(h_ctx, c_cur);
		return ACLSCAN_MALFORMED;
	}

	return ACLSCAN_OK;
}

ae2f_inline_f static aclscan_result_t aclscan_tag_u32x2_at(
		h_aclspv_ctx_t		h_ctx,
		CXCursor		c_cur,
		const char* const	rd_inp,
		aclspv_wrd_t		c_num_inp,
		const char* const	rd_tag,
		aclspv_wrd_t		c_num_tag,
		aclspv_wrd_t*		wr
		) {
	const aclscan_result_t P = aclscan_tag_prefix_at(
			h_ctx, c_cur, rd_inp, c_num_inp, rd_tag, c_num_tag);

	if(P != ACLSCAN_OK)
		return P;

	if(aclscan_tag_u32x2(rd_inp, c_num_inp, rd_tag, c_num_tag, wr)) {
		aclscan_malformed(h_ctx, c_cur);
		return ACLSCAN_MALFORMED;
	}

	return ACLSCAN_OK;
}

ae2f_inline_f static aclscan_result_t aclscan_tag_u32x3_at(
		h_aclspv_ctx_t		h_ctx,
		CXCursor		c_cur,
		const char* const	rd_inp,
		aclspv_wrd_t		c_num_inp,
		const char* const	rd_tag,
		aclspv_wrd_t		c_num_tag,
		aclspv_wrd_t*		wr
		) {
	const aclscan_result_t P = aclscan_tag_prefix_at(
			h_ctx, c_cur, rd_inp, c_num_inp, rd_tag, c_num_tag);

	if(P != ACLSCAN_OK)
		return P;

	if(aclscan_tag_u32x3(rd_inp, c_num_inp, rd_tag, c_num_tag, wr)) {
		aclscan_malformed(h_ctx, c_cur);
		return ACLSCAN_MALFORMED;
	}

	return ACLSCAN_OK;
}

ae2f_inline_f static aclscan_result_t aclscan_tag_u32x7_at(
		h_aclspv_ctx_t		h_ctx,
		CXCursor		c_cur,
		const char* const	rd_inp,
		aclspv_wrd_t		c_num_inp,
		const char* const	rd_tag,
		aclspv_wrd_t		c_num_tag,
		aclspv_wrd_t*		wr
		) {
	const aclscan_result_t P = aclscan_tag_prefix_at(
			h_ctx, c_cur, rd_inp, c_num_inp, rd_tag, c_num_tag);

	if(P != ACLSCAN_OK)
		return P;

	if(aclscan_tag_u32x7(rd_inp, c_num_inp, rd_tag, c_num_tag, wr)) {
		aclscan_malformed(h_ctx, c_cur);
		return ACLSCAN_MALFORMED;
	}

	return ACLSCAN_OK;
}

ae2f_inline_f static aclscan_result_t aclscan_tag_u64_at(
		h_aclspv_ctx_t		h_ctx,
		CXCursor		c_cur,
		const char* const	rd_inp,
		aclspv_wrd_t		c_num_inp,
		const char* const	rd_tag,
		aclspv_wrd_t		c_num_tag,
		aclspv_wrd2_t* const	wr
		) {
	const aclscan_result_t P = aclscan_tag_prefix_at(
			h_ctx, c_cur, rd_inp, c_num_inp, rd_tag, c_num_tag);

	if(P != ACLSCAN_OK)
		return P;

	if(aclscan_tag_u64(rd_inp, c_num_inp, rd_tag, c_num_tag, wr)) {
		aclscan_malformed(h_ctx, c_cur);
		return ACLSCAN_MALFORMED;
	}

	return ACLSCAN_OK;
}

ae2f_inline_f static aclscan_result_t aclscan_tag_u32_marked_n_at(
		h_aclspv_ctx_t		h_ctx,
		CXCursor		c_cur,
		const char* const	rd_inp,
		aclspv_wrd_t		c_num_inp,
		const char* const	rd_tag,
		aclspv_wrd_t		c_num_tag,
		aclspv_wrd_t*		wr,
		char*			rd_mark,
		aclspv_wrd_t		c_num_out
		) {
	const aclscan_result_t P = aclscan_tag_prefix_at(
			h_ctx, c_cur, rd_inp, c_num_inp, rd_tag, c_num_tag);

	if(P != ACLSCAN_OK)
		return P;

	if(aclscan_tag_u32_marked_n(rd_inp, c_num_inp, rd_tag, c_num_tag
				, wr, rd_mark, c_num_out)) {
		aclscan_malformed(h_ctx, c_cur);
		return ACLSCAN_MALFORMED;
	}

	return ACLSCAN_OK;
}

ae2f_inline_f static aclscan_result_t aclscan_tag_u64_marked_n_at(
		h_aclspv_ctx_t		h_ctx,
		CXCursor		c_cur,
		const char* const	rd_inp,
		aclspv_wrd_t		c_num_inp,
		const char* const	rd_tag,
		aclspv_wrd_t		c_num_tag,
		aclspv_wrd2_t* const	wr_op,
		aclspv_wrd2_t*		wr,
		char*			rd_mark,
		aclspv_wrd_t		c_num_out
		) {
	const aclscan_result_t P = aclscan_tag_prefix_at(
			h_ctx, c_cur, rd_inp, c_num_inp, rd_tag, c_num_tag);

	if(P != ACLSCAN_OK)
		return P;

	if(aclscan_tag_u64_marked_n(rd_inp, c_num_inp, rd_tag, c_num_tag
				, wr_op, wr, rd_mark, c_num_out)) {
		aclscan_malformed(h_ctx, c_cur);
		return ACLSCAN_MALFORMED;
	}

	return ACLSCAN_OK;
}

#endif
