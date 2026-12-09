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

add_subdirectory(./plain)

# example/vk-sdl holds the Vulkan + SDL examples; the top-level file checks the
# combination, so reaching here means both halves are on.
if(aclspv_example_vk AND aclspv_example_sdl)
	add_subdirectory(./vk-sdl)
endif()

if(aclspv_example_vk AND aclspv_example_glfw)
	add_subdirectory(./vk-glfw)
endif()

if(aclspv_example_vk)
	add_subdirectory(./vk)
endif()
