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

#ifndef	aclspv_execmode_h
#define aclspv_execmode_h

#define __execmode0(o)			__attribute__((annotate("aclspv_execmode0(" o ")")))
#define __execmode1(o, a1)		__attribute__((annotate("aclspv_execmode1(" o ", " a1 ")")))
#define __execmode2(o, a1, a2)		__attribute__((annotate("aclspv_execmode2(" o ", " a1 ", " a2 ")")))
#define __execmode3(o, a1, a2, a3)	__attribute__((annotate("aclspv_execmode3(" o ", " a1 ", " a2 ", " a3 ")")))

#endif
