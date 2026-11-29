# Copyright 2026 dalmurii
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
# See the LICENSE file for the full text, including LLVM Exceptions.

# what an uninitialised automatic variable holds when it is read.
#
# the answer decides whether a read of one is a BUG THAT SHOWS or a bug that
# hides: `zero` leaves a silent 0, which is a legal-looking value for a size, an
# id, or a count, and the code happily continues with it. the POISON pattern is
# not a legal size, id, or count, so the same read becomes a wrong value that the
# tests reject — a failure instead of a plausible answer.
#
# this is why the pattern, and not `zero`, is what `ae2f_UltraErrWERROR` is
# allowed to leave behind here: see `aclspv_poison_uninit_apply`, which is
# appended AFTER that warning set so its spelling is the one the compiler
# honours (the last `-ftrivial-auto-var-init` on the line wins).
#
# a compiler-side ERROR is not available: writing ONE member of a union counts
# as defining the whole object, so `-Wmaybe-uninitialized` has nothing to say
# about a member of another width being read back. catching that needs a
# RUNTIME checker — valgrind's memcheck, or clang's `-fsanitize=memory` with an
# instrumented libc — which this switch cannot replace, only keep from being
# masked in the meantime.
option(aclspv_poison_uninit
	"define an uninitialised automatic variable with a pattern no size, id or count can hold, so a read of one fails a test instead of passing a zero"
	ON)

set(aclspv_uninit_flag "")

if(aclspv_poison_uninit)
	if(CMAKE_C_COMPILER_ID STREQUAL "GNU"
			AND NOT CMAKE_C_COMPILER_VERSION VERSION_LESS 12)
		set(aclspv_uninit_flag -ftrivial-auto-var-init=pattern)
	elseif(CMAKE_C_COMPILER_ID MATCHES "Clang"
			AND NOT CMAKE_C_COMPILER_VERSION VERSION_LESS 16)
		set(aclspv_uninit_flag -ftrivial-auto-var-init=pattern)
	endif()
endif()

# apply the pattern to a target this project compiles.
function(aclspv_poison_uninit_apply TARGET)
	if(NOT aclspv_uninit_flag)
		return()
	endif()

	if(NOT TARGET ${TARGET})
		return()
	endif()

	get_target_property(prm_type ${TARGET} TYPE)

	if(prm_type STREQUAL "INTERFACE_LIBRARY")
		return()
	endif()

	# APPENDED, never set: a target's own options keep their order and this one
	# lands last, where the compiler reads it last.
	target_compile_options(${TARGET} PRIVATE ${aclspv_uninit_flag})

	message(STATUS "\t ${TARGET}\t-> ${aclspv_uninit_flag}")
endfunction()
