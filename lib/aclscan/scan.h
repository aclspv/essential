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

#endif
