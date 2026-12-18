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

#ifndef	aclutil_log_h
#define	aclutil_log_h

/** each log channel has its own default and its own compile-time switch:
 * `__ACLSPV_LOG_DEBUG` (dbg_*), `__ACLSPV_LOG_FIXME` (fixme_*),
 * `__ACLSPV_LOG_WARN` (warn_*) and `__ACLSPV_LOG_ERROR` (err_*).
 * the switch is the gate itself: 0 disables the channel, 1 enables it.
 * when no switch is defined the channel follows `DBG`, which is on unless
 * the build is NDEBUG. */
#ifndef	DBG
#	ifdef	__ACLSPV_LOG_DEBUG
#		define	DBG __ACLSPV_LOG_DEBUG
#	elif defined(NDEBUG) && NDEBUG
#		define	DBG 0
#	else
#		define DBG 1
#	endif
#endif

#ifndef	FIXME
#	ifdef	__ACLSPV_LOG_FIXME
#		define	FIXME __ACLSPV_LOG_FIXME
#	else
#		define	FIXME DBG
#	endif
#endif

#ifndef	WARN
#	ifdef	__ACLSPV_LOG_WARN
#		define	WARN __ACLSPV_LOG_WARN
#	else
#		define	WARN DBG
#	endif
#endif

#ifndef	ERROR
#	ifdef	__ACLSPV_LOG_ERROR
#		define	ERROR __ACLSPV_LOG_ERROR
#	else
#		define	ERROR	DBG
#	endif
#endif

#if	DBG
#include <stdio.h>
#define	dbg_call(func, prm)	func	prm
#else
#define	dbg_call(a, b)
#endif

#if	FIXME
#include <stdio.h>
#define	fixme_call(func, prm)	func	prm
#else
#define	fixme_call(a, b)
#endif

#if WARN
#include <stdio.h>
#define warn_call(func, prm)	func	prm
#else
#define	warn_call(a, b)
#endif

#if ERROR
#include <stdio.h>
#define	err_call(func, prm)	func	prm
#else
#define	err_call(a, b)
#endif

#define	dbg_prefix(a)	dbg_call(fprintf	, (stderr, "\n" __FILE__ " %d\n<-> ", __LINE__))
#define	fixme_prefix(a)	fixme_call(fprintf	, (stderr, "\n" __FILE__ " %d\n</> ", __LINE__))
#define	warn_prefix(a)	warn_call(fprintf	, (stderr, "\n" __FILE__ " %d\n[?] ", __LINE__))
#define err_prefix(a)	err_call(fprintf	, (stderr, "\n" __FILE__ " %d\n[X] ", __LINE__))

#define	dbg_puts(a)	{ \
	dbg_prefix(); dbg_call(fputs, (a, stderr)); \
	dbg_call(fputc, ('\n', stderr)); \
}

#define fixme_puts(a)	{ \
	fixme_prefix(); \
	fixme_call(fputs, (a, stderr)); \
	fixme_call(fputc, ('\n', stderr)); \
}

#define	warn_puts(a)	{ \
	warn_prefix(); \
	warn_call(fputs, (a, stderr)); \
	warn_call(fputc, ('\n', stderr)); \
}
#define	err_puts(a)	{ \
	err_prefix(); \
	err_call(fputs, (a, stderr)); \
	err_call(fputc, ('\n', stderr)); \
}

#endif
