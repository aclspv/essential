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

#ifndef	aclspv_diag_class_h
#define aclspv_diag_class_h

#include <aclspv/wrd.h>

/** what the compiler does when the diagnostic is raised.
 * severity says how bad it looks; class says what happens next. */
typedef aclspv_wrd_t	aclspv_diag_class_t;

enum ACLSPV_DIAG_CLASS_ {
	ACLSPV_DIAG_CLASS_NONE = 0,

	/** explains its m_parent; no effect on the output */
	ACLSPV_DIAG_CLASS_NOTE,

	/** no effect on the output */
	ACLSPV_DIAG_CLASS_WARN,

	/** recorded; the pass keeps going */
	ACLSPV_DIAG_CLASS_COLLECT,

	/** the host must enable a capability/extension/vendor lane, or fix the
	 * context setup; the source itself is not at fault. */
	ACLSPV_DIAG_CLASS_CONFIG,

	/** recorded; the construct is rejected, but the pass keeps going.
	 * `m_code` carries the specific reject code. */
	ACLSPV_DIAG_CLASS_REJECT,

	/** recorded last; `m_err` carries the reason and `m_code` is
	 * `ACLSPV_DIAG_CODE_ABORTED`. nothing emitted after this can be
	 * trusted, so no diagnostic may follow it. */
	ACLSPV_DIAG_CLASS_ABORT
};

#endif
