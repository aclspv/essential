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

cmake_minimum_required(VERSION 3.10)
enable_testing()

project(aclspv VERSION 0)

option(aclspv_llvm_from_source	"it build llvm from source when set to true without trying to find clang." OFF)
option(aclspv_essential_shared	"build aclspv::essential as shared object" ON)
option(aclspv_example		"build examples" OFF)
option(aclspv_example_vk		"build vulkan examples" OFF)
option(aclspv_example_sdl	"build sdl examples" OFF)
option(aclspv_example_glfw	"build glfw examples" OFF)
option(aclspv_spv_head_from_source "it clones spirv-header without trying to find spir-v headers" ON)

# Set this source directory as the tree root for project.
set(ae2f_ProjRoot ${CMAKE_CURRENT_SOURCE_DIR} CACHE STRING "Tree root for project")
set(ae2f_BinRoot ${CMAKE_CURRENT_BINARY_DIR} CACHE STRING "Tree root for project")
set(ae2f_submod  .submod CACHE STRING "Relative path to submodule (subdirectory)")
set(ae2f_host "http://talkischeap.work.gd/" CACHE STRING "Default git host for fetching.")

if(NOT CMAKE_BUILD_TYPE)
	set(CMAKE_BUILD_TYPE Debug)
endif()


set(ae2f_CoreScript_Wh ${ae2f_ProjRoot}/${ae2f_submod}/ae2f/CoreScript)
set(llvm_Wh ${ae2f_ProjRoot}/${ae2f_submod}/llvm/llvm-project)
if(NOT EXISTS ${ae2f_CoreScript_Wh})
	execute_process(
		COMMAND git clone ${ae2f_host}/ae2f/CoreScript
		${ae2f_CoreScript_Wh} --depth 1
		RESULT_VARIABLE ae2f_CoreScript_clone_result
		)
	if(ae2f_CoreScript_clone_result)
		message(FATAL_ERROR "failed to clone CoreScript into ${ae2f_CoreScript_Wh}: ${ae2f_CoreScript_clone_result}")
	endif()
else()
	# `ae2f_host` is the server URL: the checkout is what a working directory takes.
	execute_process(
		WORKING_DIRECTORY ${ae2f_CoreScript_Wh}
		COMMAND git pull
		RESULT_VARIABLE ae2f_CoreScript_pull_result
		)
	# a failed pull is not fatal: the existing checkout may be all this build
	# needs, and an offline configure should still work.
	if(ae2f_CoreScript_pull_result)
		message(WARNING "git pull in ${ae2f_CoreScript_Wh} failed (${ae2f_CoreScript_pull_result}); using the existing checkout")
	endif()
endif()

set(ae2f_port89_Wh ${ae2f_ProjRoot}/${ae2f_submod}/ae2f/port89)
if(NOT EXISTS ${ae2f_port89_Wh})
	execute_process(
		COMMAND git clone ${ae2f_host}/ae2f/port89
		${ae2f_port89_Wh} --depth 1
		)
endif()

# add subdirectory
if(NOT TARGET ae2f::CoreScript)
	add_subdirectory(${ae2f_CoreScript_Wh} ${ae2f_BinRoot}/${ae2f_submod}/ae2f/CoreScript)
endif()

if(aclspv_llvm_from_source)
	set(Clang_FOUND "")
else()
	find_package(Clang QUIET)

	if(Clang_FOUND)
		unset(Clang_FOUND)
		set(Clang_FOUND libclang)
	else()
		unset(Clang_FOUND)
		find_library(Clang_FOUND
			clang clang.lib libclang libclang.lib
			PATH_SUFFIXES lib
			HINTS "C:\\Program Files\\LLVM\\lib"
			)
	endif()
endif()

if(Clang_FOUND)
	message(STATUS "clang is found")
else()
	unset(Clang_FOUND)
	set(Clang_FOUND libclang)
	if(NOT EXISTS ${llvm_Wh})
		execute_process(
			COMMAND git clone https://github.com/llvm/llvm-project
			${llvm_Wh} --depth 1
			)
	endif()

	set(CLANG_BUILD_TOOLS OFF)
	set(LLVM_BUILD_TOOLS OFF)
	set(CLANG_ENABLE_STATIC_ANALYZER OFF)
	set(CLANG_ENABLE_ARCMT OFF)
	set(LLVM_ENABLE_ZLIBS OFF)
	set(LLVM_ENABLE_TERMINFO OFF)
	set(LLVM_ENABLE_LIBXML2 OFF)
	set(LLVM_INCLUDE_TESTS OFF)
	set(LLVM_INCLUDE_EXAMPLES OFF)
	set(LLVM_INCLUDE_BENCHMARKS OFF)
	set(LLVM_INSTALL_UTILS OFF)

	if(EMSCRIPTEN)
		set(LLVM_ENABLE_PROJECTS "lld;clang" CACHE STRING "")
		set(LLD_DIR "${CMAKE_CURRENT_BINARY_DIR}/lld-cmake-stub" CACHE PATH "")
		file(WRITE "${LLD_DIR}/LLDConfig.cmake" "# Stub for in-tree Emscripten build\n")
	else()
		set(LLVM_ENABLE_PROJECTS "clang")
	endif()

	add_subdirectory(
		${llvm_Wh}/llvm
		${ae2f_BinRoot}/${ae2f_submod}/llvm/llvm-project/llvm
		)
endif()


ae2f_CoreLibFetchX(ae2f Core	main)
ae2f_CoreLibFetchX(ae2f Pat	master)
ae2f_CoreLibFetchX(ae2f Sys	main)
ae2f_CoreLibFetchX(ae2f num	master)
ae2f_CoreLibFetchX(ae2f xscanf	master)

ae2fpreproctent_rel(port89 ${ae2f_port89_Wh} "ae2f/port89")

if(aclspv_spv_head_from_source)
	ae2f_CoreLibFetch_DNS(KhronosGroup KhronosGroup SPIRV-Headers main https://github.com/)
else()
	ae2f_CoreLibFetchX_DNS(KhronosGroup KhronosGroup SPIRV-Headers main https://github.com/)
endif()

find_path(
	spirv_inc
	NAMES spirv/unified1/spirv.h
	REQUIRED
	HINTS
	${ae2f_ProjRoot}/${ae2f_submod}/
	$ENV{PATH}

	PATH_SUFFIXES	
	include
	SPIRV-Headers/include
	KhronosGroup/SPIRV-Headers/include
	NO_CMAKE_FIND_ROOT_PATH
	)
find_path(
	clang_inc NAMES clang-c/Index.h
	REQUIRED
	HINTS
	${ae2f_ProjRoot}/${ae2f_submod}/
	$ENV{PATH}

	PATH_SUFFIXES
	include
	clang/include
	llvm-project/clang/include
	llvm/llvm-project/clang/include
	NO_CMAKE_FIND_ROOT_PATH
	)

file(GLOB_RECURSE spirv_headers ${spirv_inc}/spirv/*.h)
file(GLOB_RECURSE clang_headers ${clang_inc}/clang-c/*.h)

set(head_gen "")

foreach(header ${spirv_headers})
	file(RELATIVE_PATH header_rel ${spirv_inc} ${header})
	get_filename_component(header_rel_par ${header_rel} DIRECTORY)
	set(header_out ${PROJECT_BINARY_DIR}/3rdinc/${header_rel})
	file(MAKE_DIRECTORY ${PROJECT_BINARY_DIR}/3rdinc/${header_rel_par})
	add_custom_command(
		OUTPUT ${header_out}
		DEPENDS ${header} ${port89_dep}
		COMMAND ${port89_exe} "aclspv_swrd2_t" "aclspv_wrd2_t"  ${header} ${header_out}
		)

	set(head_gen ${head_gen} ${header_out})
endforeach()

foreach(header ${clang_headers})
	file(RELATIVE_PATH header_rel ${clang_inc} ${header})
	get_filename_component(header_rel_par ${header_rel} DIRECTORY)
	set(header_out ${PROJECT_BINARY_DIR}/3rdinc/${header_rel})
	file(MAKE_DIRECTORY ${PROJECT_BINARY_DIR}/3rdinc/${header_rel_par})
	add_custom_command(
		OUTPUT ${header_out}
		DEPENDS ${header} ${port89_dep}
		COMMAND ${port89_exe} "aclspv_swrd2_t" "aclspv_wrd2_t" ${header} ${header_out}
		)

	set(head_gen ${head_gen} ${header_out})
endforeach()

ae2f_CoreLibTentConfigCustom(
	common	INTERFACE
	inc aclspv
	${PROJECT_SOURCE_DIR}/cfg/aclspv-common.cmake.in
	inc/aclspv.h
	inc/aclspv.hh
	)

target_include_directories(aclspv-common
	INTERFACE $<BUILD_INTERFACE:${spirv_inc}>
	INTERFACE $<BUILD_INTERFACE:${clang_inc}>
	INTERFACE $<INSTALL_INTERFACE:inc>
	)

install(DIRECTORY inc
	DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
	)

add_subdirectory(src)
include(./cmake/abitent.cmake)
include(./cmake/test.cmake)

aclspv_abitent(aclsym)
aclspv_abitent(aclconst)
aclspv_abitent(aclcur)
aclspv_abitent(aclexpr)
aclspv_abitent(aclemit)
aclspv_abitent(aclcfg)
aclspv_abitent(aclmem)
aclspv_abitent(aclty)
aclspv_abitent(aclval)
aclspv_abitent(acldiag)

aclspv_abitent(essential-public)

target_link_libraries(aclspv-aclmem PUBLIC aclspv::aclcfg)

target_link_libraries(aclspv-essential-public
	PRIVATE	$<BUILD_INTERFACE:aclspv::common>
	)

if(aclspv_essential_shared)
	ae2f_CoreLibTentConfigCustom(
		essential	SHARED
		inc			aclspv
		${PROJECT_SOURCE_DIR}/cfg/aclspv-essential.cmake.in
		)

	set(ACLSPV_SHARED 1)
else()
	ae2f_CoreLibTentConfigCustom(
		essential	STATIC
		inc			aclspv
		${PROJECT_SOURCE_DIR}/cfg/aclspv-essential.cmake.in
		)

	set(ACLSPV_SHARED 0)
endif()

target_link_libraries(aclspv-essential
	PUBLIC	aclspv::common
	PRIVATE	$<BUILD_INTERFACE:aclspv::aclsym>
	PRIVATE	$<BUILD_INTERFACE:aclspv::aclconst>
	PRIVATE	$<BUILD_INTERFACE:aclspv::aclcur>
	PRIVATE	$<BUILD_INTERFACE:aclspv::aclexpr>
	PRIVATE	$<BUILD_INTERFACE:aclspv::aclemit>
	PRIVATE	$<BUILD_INTERFACE:aclspv::aclmem>
	PRIVATE	$<BUILD_INTERFACE:aclspv::aclcfg>
	PRIVATE	$<BUILD_INTERFACE:aclspv::aclty>
	PRIVATE	$<BUILD_INTERFACE:aclspv::aclval>
	PRIVATE	$<BUILD_INTERFACE:aclspv::acldiag>
	PRIVATE $<BUILD_INTERFACE:aclspv::essential-public>
	)

target_link_libraries(aclspv-common
	INTERFACE	${Clang_FOUND}
	INTERFACE	ae2f::Core
	INTERFACE	ae2f::Pat
	INTERFACE	$<BUILD_INTERFACE:SPIRV-Headers::SPIRV-Headers>
	)

add_library(aclspv-essential-test INTERFACE)

if(ae2f_TEST)
	target_link_libraries(aclspv-essential-test 
		INTERFACE aclspv::essential
		)

	target_include_directories(aclspv-essential-test
		INTERFACE $<BUILD_INTERFACE:${PROJECT_BINARY_DIR}/3rdinc>
		)
endif()

target_include_directories(aclspv-essential-test
	INTERFACE $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/test/inc/>
	)

ae2f_CoreTestTentVerbose(aclspv-essential-test ./test/util)
ae2f_CoreTestTentVerbose(aclspv-essential-test ./test/diag)

# one build target that materialises every module the tests can write.
aclspv_spv_target()

if(ae2f_TEST)
	# tests that drive the internal library modules directly (not just the
	# public aclspv API) link the object libraries themselves.
	foreach(prm_internal_test
			scale
			lblpure
			fnpure
			dom
			loopvec
			splice
			aclsym
			)
		target_link_libraries(Test-c-aclspv-essential-test-${prm_internal_test}
			PRIVATE	$<BUILD_INTERFACE:aclspv::aclsym>
			PRIVATE	$<BUILD_INTERFACE:aclspv::aclconst>
			PRIVATE	$<BUILD_INTERFACE:aclspv::aclcur>
			PRIVATE	$<BUILD_INTERFACE:aclspv::aclexpr>
			PRIVATE	$<BUILD_INTERFACE:aclspv::aclemit>
			PRIVATE	$<BUILD_INTERFACE:aclspv::aclmem>
			PRIVATE	$<BUILD_INTERFACE:aclspv::aclty>
			PRIVATE	$<BUILD_INTERFACE:aclspv::aclval>
			PRIVATE	$<BUILD_INTERFACE:aclspv::aclcfg>
			PRIVATE	$<BUILD_INTERFACE:aclspv::acldiag>
			PRIVATE $<BUILD_INTERFACE:aclspv::common-essential>
			)
	endforeach()
endif()


include(./cmake/predef.cmake)

message(STATUS "[aclspv_essential_predef]")


aclspv_predef_switch(aclspv-common		INTERFACE "ACLSPV_SHARED"		0)
aclspv_predef_switch(aclspv-common		INTERFACE "ACLSPV_SCLR_F4_E2M1"		1)
aclspv_predef_switch(aclspv-common		INTERFACE "ACLSPV_SCLR_F6_E2M3"		1)
aclspv_predef_switch(aclspv-common		INTERFACE "ACLSPV_SCLR_F6_E3M2"		1)
aclspv_predef_switch(aclspv-common		INTERFACE "ACLSPV_SCLR_F8_E4M3"		1)
aclspv_predef_switch(aclspv-common		INTERFACE "ACLSPV_SCLR_F8_E5M2"		1)
aclspv_predef_switch(aclspv-common		INTERFACE "ACLSPV_SCLR_F8_E8M0"		1)
aclspv_predef_switch(aclspv-common		INTERFACE "ACLSPV_SCLR_F16"		1)
aclspv_predef_switch(aclspv-common		INTERFACE "ACLSPV_SCLR_BF16"		1)
aclspv_predef_switch(aclspv-common		INTERFACE "ACLSPV_BF16_ARITHMETIC"	1)
aclspv_predef_switch(aclspv-common-essential 	INTERFACE "ACLSPV_OpCapabilityKernel" "0")
aclspv_predef_switch(aclspv-common-essential	INTERFACE "ACLSPV_OpCapabilityShader" "1")
aclspv_predef_switch(aclspv-common-essential	INTERFACE "ACLSPV_CHECK_EXTRA" 1)
# release keeps ERROR on; Debug also keeps WARN, FIXME and DBG on.
if(CMAKE_BUILD_TYPE MATCHES "^Debug$")
	set(_aclspv_log_default 1)
else()
	set(_aclspv_log_default 0)
endif()

aclspv_predef_switch(aclspv-common-essential	INTERFACE "ACLSPV_LOG_DEBUG" ${_aclspv_log_default})
aclspv_predef_switch(aclspv-common-essential	INTERFACE "ACLSPV_LOG_FIXME" ${_aclspv_log_default})
aclspv_predef_switch(aclspv-common-essential	INTERFACE "ACLSPV_LOG_WARN" ${_aclspv_log_default})
aclspv_predef_switch(aclspv-common-essential	INTERFACE "ACLSPV_LOG_ERROR" 1)
unset(_aclspv_log_default)

aclspv_predef_switch(aclspv-common-essential	INTERFACE "ACLSPV_ATTR_ALIASES" 0)
aclspv_predef_switch(aclspv-common-essential	INTERFACE "ACLSPV_SYMBOL" 0)
aclspv_predef_switch(aclspv-common-essential	INTERFACE "ACLSPV_ATOMIC_ID" 0)
aclspv_predef_switch(aclspv-common-essential	INTERFACE "ACLSPV_OPACC_IDX_MAX" 64)
aclspv_predef_switch(aclspv-common-essential	INTERFACE "ACLSPV_NO_MALLOC" 1)
aclspv_predef_switch(aclspv-common-essential	INTERFACE "ACLSPV_ROOT_PATH" "\"${PROJECT_SOURCE_DIR}\"")

# the VENDOR lanes. one switch each, registered on the shared common-essential
# target: a vendor lane is read in more than one module — the builtin tables and
# the carve in aclexpr, the entry-point decorations in aclem, the image TYPE in
# aclty — and every module must see the same answer.
aclspv_predef_switch(aclspv-common-essential	INTERFACE "ACLSPV_SUPPORT_INTEL"	0)
aclspv_predef_switch(aclspv-common-essential	INTERFACE "ACLSPV_SUPPORT_AMD"	0)
aclspv_predef_switch(aclspv-common-essential	INTERFACE "ACLSPV_SUPPORT_NV"	0)
aclspv_predef_switch(aclspv-common-essential	INTERFACE "ACLSPV_SUPPORT_QCOM"	0)

aclspv_predef_switch(aclspv-aclty	PUBLIC		"ACLSPV_TYPE_FLOAT_ALIAS" 1)
aclspv_predef_switch(aclspv-aclty	PUBLIC		"ACLSPV_MATRIX" 1)
aclspv_predef_switch(aclspv-aclmem	PUBLIC		"ACLMEMCPY" 0)
aclspv_predef_switch(aclspv-aclmem	PUBLIC		"ACLMEMZERO" 0)

aclspv_predef_switch(aclspv-aclexpr	PRIVATE		"ACLSPV_MATH_LITERAL"	1)
aclspv_predef_switch(aclspv-aclexpr	PRIVATE		"ACLSPV_MATH_DEFUALT"	"ACLSPV_ID_F32")
aclspv_predef_switch(aclspv-aclexpr	PRIVATE		"ACLSPV_MATH_NR" 0)	# not ready
aclspv_predef_switch(aclspv-aclexpr	PRIVATE		"ACLSPV_MATH_NR_RSQRTF_MAGIC"	0x5f375a86)
aclspv_predef_switch(aclspv-aclexpr	PRIVATE		"ACLSPV_MATH_NR_IT"		2)
aclspv_predef_switch(aclspv-aclcur	PRIVATE		"ACLSPV_MAX_OPRND"		"0x100")
aclspv_predef_switch(aclspv-aclexpr	PRIVATE		"ACLSPV_MAX_OPRND"		"${ACLSPV_MAX_OPRND}")
# the dead-block sweep in the aclcur RA pipeline (lib/aclcur/ra/deadblk.c).
# off removes the pass from the RA pass table and compiles its body out.
aclspv_predef_switch(aclspv-aclcur	PRIVATE		"ACLSPV_RA_DEADBLK"		1)

aclspv_predef_switch(aclspv-essential-test INTERFACE	"ACLSPV_RSC_DIR"	"\"${PROJECT_SOURCE_DIR}/rsc\"")
# the build's generated includes: the SPIR-V headers a shader may include as
# <spirv/unified1/spirv.h>, and anything else copied into 3rdinc.
aclspv_predef_switch(aclspv-essential-test INTERFACE	"ACLSPV_BUILD_DIR"	"\"${PROJECT_BINARY_DIR}\"")

target_link_libraries(aclspv-essential-public PRIVATE ae2f::Sys)
target_link_libraries(aclspv-aclcfg PRIVATE ae2f::Sys)

# C++ shader variants (SPIR-V 1.3 / 1.4, GLSL450) are independent of
# ae2f_CXX; register them with the same SPIR-V plumbing.
aclspv_CoreTestTentVerbose(aclspv-essential-test ./test/compile)
aclspv_test_cxx(aclspv-essential-test ./test/compile)

# environment-specific lowering: OpenCL physical addressing and Kernel rules
aclspv_CoreTestTentVerbose(aclspv-essential-test ./test/ocl)

# the device headers under rsc/inc/aclspv-dev: a shader includes them by name and the
# module must carry the declarations those names promise.
aclspv_CoreTestTentVerbose(aclspv-essential-test ./test/hdr)

if(ACLSPV_SCLR_F16)
	aclspv_CoreTestTentVerbose(aclspv-essential-test ./test/comp-f16/)
endif()

if(ACLSPV_SCLR_BF16)
	aclspv_CoreTestTentVerbose(aclspv-essential-test ./test/comp-bf16/)
endif()

if(ACLSPV_SCLR_F4_E2M1)
	aclspv_CoreTestTentVerbose(aclspv-essential-test ./test/comp-fp4/)
endif()

if(ACLSPV_SCLR_F6_E2M3 AND ACLSPV_SCLR_F6_E3M2)
	aclspv_CoreTestTentVerbose(aclspv-essential-test ./test/comp-fp6/)
endif()

if(ACLSPV_SCLR_F8_E4M3 AND ACLSPV_SCLR_F8_E5M2)
	aclspv_CoreTestTentVerbose(aclspv-essential-test ./test/comp-fp8/)
endif()

if(ACLSPV_SCLR_F8_E8M0)
	aclspv_CoreTestTentVerbose(aclspv-essential-test ./test/comp-e8m0/)
endif()

if(ACLSPV_MATRIX)
	aclspv_CoreTestTentVerbose(aclspv-essential-test ./test/mat/)

	# the negative counterpart writes no module, so it carries no spirv-val.
	ae2f_CoreTestTentVerbose(aclspv-essential-test ./test/mat-fail/)
endif()

# the atomic rejections write no module, so they carry no spirv-val.
ae2f_CoreTestTentVerbose(aclspv-essential-test ./test/atomic-fail/)

# the compose rejections write no module either: the constituent shape is
# checked before OpCompositeConstruct is emitted.
ae2f_CoreTestTentVerbose(aclspv-essential-test ./test/compose-fail/)

# the bitcast rejections write no module either: the total bit width is
# checked before OpBitcast is emitted.
ae2f_CoreTestTentVerbose(aclspv-essential-test ./test/bitcast-fail/)

# init/build configuration rejections write no module either.
ae2f_CoreTestTentVerbose(aclspv-essential-test ./test/config-fail/)

# OpenCL Kernel rejections write no module: no validator step.
ae2f_CoreTestTentVerbose(aclspv-essential-test ./test/ocl-fail/)

# the group rejections write no module either: each is a call the instruction
# does not allow, refused before anything is emitted.
ae2f_CoreTestTentVerbose(aclspv-essential-test ./test/group-fail/)

# the geometry / tessellation stage rejections write no module either: the
# mode a stage cannot run without is checked before OpEntryPoint is emitted.
ae2f_CoreTestTentVerbose(aclspv-essential-test ./test/geom-fail/)

# the mesh stage rejections write no module either: the mode a stage cannot
# run without is checked before the entry point is emitted.
ae2f_CoreTestTentVerbose(aclspv-essential-test ./test/mesh-fail/)

# the ray tracing stage rejections write no module either: a stage that is not
# lowered yet is refused before the entry point is emitted.
ae2f_CoreTestTentVerbose(aclspv-essential-test ./test/ray-fail/)

# the image rejections write no module either: the type or the call is refused
# before the module is written.
ae2f_CoreTestTentVerbose(aclspv-essential-test ./test/img-fail/)

# every VENDOR lane is gated TWICE: the build decides whether the lane exists
# (`ACLSPV_SUPPORT_*`), and the context decides whether one module may use it
# (`ACLSPV_CTX_FLAG0_VENDOR_*` in usrcfg.m_flag0). both halves are tested here:
#
#   test/comp-<vendor>/          lane on, flags on   -> compiles
#   test/comp-<vendor>-noflag/   lane on, flag off   -> refused at the use
#   test/img-fail-no-<vendor>/   lane off            -> unknown builtin
#
# the vendor opcodes the installed validator cannot name yet stay compile-only
# (see docs/unvalidated.adoc).
if(ACLSPV_SUPPORT_QCOM)
	# the decorations and the weighted / box / block-match forms are
	# validator-clean.
	aclspv_CoreTestTentVerbose(aclspv-essential-test ./test/comp-qcom/)

	# the vector read/write opcodes (4537 / 4538) and capability 4509 are newer
	# than the installed validator, so these stay compile-only. see
	# docs/unvalidated.adoc.
	ae2f_CoreTestTentVerbose(aclspv-essential-test ./test/comp-qcom-noval/)

	# the lane exists, but a context without ACLSPV_CTX_FLAG0_VENDOR_QCOM may
	# not use it, so the module is never written: no validator step here.
	ae2f_CoreTestTentVerbose(aclspv-essential-test ./test/comp-qcom-noflag/)
else()
	# with the lane off, a declared QCOM builtin is refused as an unknown
	# builtin: no vendor opcode can reach the module.
	ae2f_CoreTestTentVerbose(aclspv-essential-test ./test/img-fail-no-qcom/)
endif()

if(ACLSPV_SUPPORT_NV)
	# the NV image lane: footprint sampling and the bindless conversions.
	aclspv_CoreTestTentVerbose(aclspv-essential-test ./test/comp-nv/)

	# OpenCL vendor image path: compile-only (the installed validator cannot
	# name the NV image instructions under the OpenCL target).
	ae2f_CoreTestTentVerbose(aclspv-essential-test ./test/comp-nv-noval/)

	# the lane exists, but a context without ACLSPV_CTX_FLAG0_VENDOR_NV may
	# not use it, so the module is never written: no validator step here.
	ae2f_CoreTestTentVerbose(aclspv-essential-test ./test/comp-nv-noflag/)
else()
	ae2f_CoreTestTentVerbose(aclspv-essential-test ./test/img-fail-no-nv/)
endif()

if(ACLSPV_SUPPORT_AMD)
	aclspv_CoreTestTentVerbose(aclspv-essential-test ./test/comp-amd/)

	# the lane exists, but a context without ACLSPV_CTX_FLAG0_VENDOR_AMD may
	# not use it, so the module is never written: no validator step here.
	ae2f_CoreTestTentVerbose(aclspv-essential-test ./test/comp-amd-noflag/)
endif()

if(ACLSPV_SUPPORT_INTEL)
	# i16 atomics can be validated by the installed SPIRV-Tools.
	aclspv_CoreTestTentVerbose(aclspv-essential-test ./test/atomic-intel)

	# bfloat16 atomics are compile-only: the installed validator does not
	# accept them yet. see docs/unvalidated.adoc.
	ae2f_CoreTestTentVerbose(aclspv-essential-test ./test/atomic-intel-noval)

	# the Intel image lane: bindless handles and the subgroup block / media
	# block forms.
	aclspv_CoreTestTentVerbose(aclspv-essential-test ./test/comp-intel/)

	# OpTypeVmeImageINTEL is a VENDOR type the installed validator does not
	# accept yet, so the VME case stays compile-only. see docs/unvalidated.adoc.
	ae2f_CoreTestTentVerbose(aclspv-essential-test ./test/comp-intel-noval/)

	# the lane exists, but a context without ACLSPV_CTX_FLAG0_VENDOR_INTEL may
	# not use it, so the module is never written: no validator step here.
	ae2f_CoreTestTentVerbose(aclspv-essential-test ./test/comp-intel-noflag/)
else()
	ae2f_CoreTestTentVerbose(aclspv-essential-test ./test/img-fail-no-intel/)
endif()

if(NOT aclspv_example)
	# the halves are only reachable through aclspv_example: a half switched on
	# without it would silently build nothing.
	if(aclspv_example_vk OR aclspv_example_sdl)
		message(FATAL_ERROR "aclspv_example_vk / aclspv_example_sdl need aclspv_example ON")
	endif()
elseif(NOT aclspv_example_vk AND NOT aclspv_example_sdl)
	# aclspv_example alone has the plain examples only; say so, it is a legal build.
	message(STATUS "aclspv_example is ON with neither aclspv_example_vk nor aclspv_example_sdl: only example/plain is built")
elseif(NOT aclspv_example_vk)
	# every example under example/vk-sdl needs a Vulkan device AND an SDL window,
	# so the SDL half alone cannot build anything.
	message(FATAL_ERROR "aclspv_example_sdl needs aclspv_example_vk ON: every example under example/vk-sdl needs both")
endif()

message(STATUS ""
	"[aclspv_essential]\n"
	"\taclspv_llvm_from_source: ${aclspv_llvm_from_source}\n"
	"\taclspv_essential_shared: ${aclspv_essential_shared}\n"
	"\taclspv_spv_head_from_source: ${aclspv_spv_head_from_source}\n"
	"\taclspv_example: ${aclspv_example}\n"
	"\taclspv_example_vk: ${aclspv_example_vk}\n"
	"\taclspv_example_sdl: ${aclspv_example_sdl}\n"
	"\tACLSPV_LOG_DEBUG: ${ACLSPV_LOG_DEBUG}\n"
	"\tACLSPV_LOG_FIXME: ${ACLSPV_LOG_FIXME}\n"
	"\tACLSPV_LOG_WARN: ${ACLSPV_LOG_WARN}\n"
	"\tACLSPV_LOG_ERROR: ${ACLSPV_LOG_ERROR}"
	)

if(ACLSPV_MATH_LITERAL)
	find_library(MATH_LIBRARY m)
	if(MATH_LIBRARY)
		target_link_libraries(aclspv-aclexpr PRIVATE ${MATH_LIBRARY})
	endif()
endif()

if(aclspv_example)
	add_subdirectory(./example/)
endif()

message(STATUS "clang: ${Clang_FOUND}")
