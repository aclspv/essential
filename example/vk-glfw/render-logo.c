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

/**
 * @file render-logo.c
 *
 * open a GLFW window, compile `rsc/example/vk/logo.c`, and draw the aclspv
 * logo with it. the shader source is the SAME file `example/vk/raw-logo.c`
 * uses: one module carries `vs_main` (a full-screen triangle) and `fs_main`
 * (the logo, rebuilt from polygon and stroke sdfs), and both are named here as
 * the two stages of one graphics pipeline.
 *
 * close the window, or press ESC / Q, to quit.
 */

#include <aclspv.h>

#include <vulkan/vulkan.h>
#include <GLFW/glfw3.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>


#define VK_CHECK(call)                                                        \
	do {                                                                      \
		VkResult _r = (call);                                                 \
		if (_r != VK_SUCCESS && _r != VK_SUBOPTIMAL_KHR) {                  \
			fprintf(stderr, "%s failed: %d\n", #call, (int)_r);               \
			exit(EXIT_FAILURE);                                               \
		}                                                                     \
	} while (0)

/* ── repair the module's ID bound ──────────────────────────────────────── */

/**
 * `aclspv_dump_ctx_output` writes the WORD COUNT into the header's ID-bound
 * field (word 3), but a constant-heavy shader can allocate ids past that
 * count, and `spirv-val` then rejects the module ("Result <id> ... must be
 * less than the ID bound"). the bound is a host-side header value, so we scan
 * the instruction stream for the largest id any instruction names or defines
 * and store one past it. this does not touch any instruction, only the header
 * word the validator reads.
 */
static void s_fix_id_bound(aclspv_wrd_t *words, size_t n) {
	size_t i = 5;              /* first instruction after the 5-word header */
	aclspv_wrd_t c_maxid = 0;

	while (i < n) {
		const aclspv_wrd_t c_wc = (words[i] >> 16) & 0xffffu;
		const aclspv_wrd_t c_op = words[i] & 0xffffu;

		if (c_wc == 0) break;

		/* skip the words that are STRING literals or plain data, where a byte
		 * run can look like a large id. OpName(5)/OpMemberName(6)/
		 * OpString(7)/OpSource(3)/OpSourceExtension(4) carry names; only the
		 * leading id operand is an id. OpEntryPoint(15) and OpExecutionMode
		 * carry a name string after their ids. */
		if (c_op == 5u || c_op == 6u || c_op == 7u) {
			/* 5,6: result id then string; 7: result id then string */
			if (c_wc > 1 && words[i + 1] > c_maxid && words[i + 1] < 0x80000000u)
				c_maxid = words[i + 1];
		} else if (c_op == 3u || c_op == 4u) {
			/* OpSource / OpSourceExtension: no ids worth counting past max */
		} else {
			size_t j;
			for (j = 1; j < c_wc && i + j < n; ++j) {
				if (words[i + j] > c_maxid && words[i + j] < 0x400000u)
					c_maxid = words[i + j];
			}
		}
		i += c_wc;
	}

	words[3] = c_maxid + 1;
}

/* ── compile the shared shader source → SPIR-V words ───────────────────── */
static aclspv_wrd_t *s_compile(size_t *r_words) {
	x_aclspv_ctx ctx;
	aclspv_usrcfg_t cfg;
	const char *argv[] = {
		__ACLSPV_RSC_DIR "/example/vk/logo.c",
		"-I", __ACLSPV_RSC_DIR "/inc",
		"-I", __ACLSPV_BUILD_DIR "/3rdinc"
	};
	aclspv_compile_t ret;
	aclspv_wrd_t *words = NULL;

	memset(&cfg, 0, sizeof(cfg));
	cfg.m_flag0 = ACLSPV_CTX_FLAG0_SYMBOL | ACLSPV_CTX_FLAG0_DUMP_DIAGNOSTICS;
	cfg.m_mdl_addr = SpvAddressingModelLogical;
	cfg.m_mdl_mem = SpvMemoryModelGLSL450;
	cfg.m_ver_spv = aclspv_ver_spv(1, 3);
	cfg.m_layout_default = ACLSPV_LAYOUT_MAX;

	ret = aclspv_init_ctx(&ctx, &cfg);
	if (ret != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "init_ctx failed: %d\n", (int)ret);
		return NULL;
	}

	/* the source is on disk: `build3` takes no unsaved files. */
	ret = aclspv_ctx_build3(&ctx, NULL, 0, argv, 5, 0);
	if (ret != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "compile failed: %d\n", (int)ret);
		aclspv_fini_ctx(&ctx);
		return NULL;
	}

	{
		aclspv_wrdcount_t count = 0;
		ret = aclspv_dump_ctx_output(&ctx, &count, &words);
		if (ret != ACLSPV_COMPILE_OK) {
			fprintf(stderr, "dump failed: %d\n", (int)ret);
			aclspv_fini_ctx(&ctx);
			return NULL;
		}
		*r_words = (size_t)count;

		/* repair the header's ID bound (see s_fix_id_bound). */
		s_fix_id_bound(words, (size_t)count);

		{
			const char *dump = getenv("PATH_LOGO_SPV");
			if (dump) {
				FILE *f = fopen(dump, "wb");
				if (f) {
					fwrite(words, sizeof(aclspv_wrd_t), count, f);
					fclose(f);
				}
			}
		}
	}

	aclspv_fini_ctx(&ctx);
	return words;
}



/* report any GLFW error to stderr, so a failed surface names its cause. */
static void s_glfw_error(int code, const char *desc) {
	fprintf(stderr, "glfw error %d: %s\n", code, desc ? desc : "?");
}

int main(void) {
	size_t words = 0;
	aclspv_wrd_t *spirv = s_compile(&words);
	VkInstance instance;
	VkSurfaceKHR surface;
	VkPhysicalDevice phys = VK_NULL_HANDLE;
	uint32_t qf = 0;
	VkDevice device;
	VkQueue queue;
	VkSwapchainKHR swapchain;
	uint32_t sc_count = 0;
	VkImage *sc_images = NULL;
	VkImageView *sc_views = NULL;
	VkFramebuffer *fbs = NULL;
	VkCommandBuffer *cmds = NULL;
	VkSemaphore *sem_avail = NULL, *sem_done = NULL;
	VkFence *fences = NULL;
	VkRenderPass rp;
	VkPipelineLayout layout;
	VkPipeline pipeline;
	VkCommandPool pool;
	VkPipelineShaderStageCreateInfo stages[2];
	VkShaderModule vs_module, fs_module;
	VkSurfaceFormatKHR surf_fmt;
	VkExtent2D extent;
	VkPresentModeKHR present_mode;
	int width = 800, height = 800;

	if (!spirv) return EXIT_FAILURE;
	fputs("compile is done\n", stderr);

	/* ── GLFW ─────────────────────────────────────────────────────────── */
	glfwSetErrorCallback(s_glfw_error);
	if (!glfwInit()) {
		fputs("glfwInit failed\n", stderr);
		return EXIT_FAILURE;
	}
	if (!glfwVulkanSupported()) {
		fputs("GLFW reports no Vulkan support\n", stderr);
		return EXIT_FAILURE;
	}

	glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
	glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);
	{
		GLFWwindow *window = glfwCreateWindow(width, height, "aclspv logo", NULL, NULL);
		if (!window) {
			fputs("glfwCreateWindow failed\n", stderr);
			return EXIT_FAILURE;
		}

		/* ── instance ─────────────────────────────────────────────────── */
		{
			uint32_t ext_count = 0;
			const char **exts = glfwGetRequiredInstanceExtensions(&ext_count);
			VkApplicationInfo app = {};
			VkInstanceCreateInfo ci = {};

			app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
			app.pApplicationName = "aclspv logo";
			app.apiVersion = VK_API_VERSION_1_1;

			ci.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
			ci.pApplicationInfo = &app;
			ci.enabledExtensionCount = ext_count;
			ci.ppEnabledExtensionNames = exts;
			VK_CHECK(vkCreateInstance(&ci, NULL, &instance));

			{
				VkResult sr = glfwCreateWindowSurface(instance, window, NULL, &surface);
				if (sr != VK_SUCCESS) {
					const char *desc = NULL;
					glfwGetError(&desc);
					fprintf(stderr, "glfwCreateWindowSurface failed: %d (%s)\n",
							(int)sr, desc ? desc : "?");
					return EXIT_FAILURE;
				}
			}
		}

		/* ── physical device with a present-capable graphics queue ────── */
		{
			uint32_t n = 0, i;
			VkPhysicalDevice *devs;

			vkEnumeratePhysicalDevices(instance, &n, NULL);
			devs = (VkPhysicalDevice *)malloc(sizeof(VkPhysicalDevice) * n);
			VK_CHECK(vkEnumeratePhysicalDevices(instance, &n, devs));

			for (i = 0; i < n && !phys; ++i) {
				uint32_t qn = 0, j;
				VkQueueFamilyProperties *qfs;
				vkGetPhysicalDeviceQueueFamilyProperties(devs[i], &qn, NULL);
				qfs = (VkQueueFamilyProperties *)malloc(sizeof(VkQueueFamilyProperties) * qn);
				vkGetPhysicalDeviceQueueFamilyProperties(devs[i], &qn, qfs);
				for (j = 0; j < qn; ++j) {
					VkBool32 present = VK_FALSE;
					vkGetPhysicalDeviceSurfaceSupportKHR(devs[i], j, surface, &present);
					if ((qfs[j].queueFlags & VK_QUEUE_GRAPHICS_BIT) && present) {
						phys = devs[i];
						qf = j;
						break;
					}
				}
				free(qfs);
			}
			free(devs);
			if (!phys) { fputs("no suitable device\n", stderr); return EXIT_FAILURE; }
		}

		/* ── device ──────────────────────────────────────────────────── */
		{
			float prio = 1.0f;
			VkDeviceQueueCreateInfo qci = {};
			VkDeviceCreateInfo dci = {};
			const char *dexts[] = { VK_KHR_SWAPCHAIN_EXTENSION_NAME };

			qci.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
			qci.queueFamilyIndex = qf;
			qci.queueCount = 1;
			qci.pQueuePriorities = &prio;

			dci.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
			dci.queueCreateInfoCount = 1;
			dci.pQueueCreateInfos = &qci;
			dci.enabledExtensionCount = 1;
			dci.ppEnabledExtensionNames = dexts;

			VK_CHECK(vkCreateDevice(phys, &dci, NULL, &device));
			vkGetDeviceQueue(device, qf, 0, &queue);
		}

		/* ── swapchain ───────────────────────────────────────────────── */
		{
			VkSurfaceCapabilitiesKHR caps;
			uint32_t fc = 0, mc = 0, i, count;
			VkSurfaceFormatKHR *fv;
			VkPresentModeKHR *mv;

			vkGetPhysicalDeviceSurfaceCapabilitiesKHR(phys, surface, &caps);
			vkGetPhysicalDeviceSurfaceFormatsKHR(phys, surface, &fc, NULL);
			fv = (VkSurfaceFormatKHR *)malloc(sizeof(VkSurfaceFormatKHR) * fc);
			vkGetPhysicalDeviceSurfaceFormatsKHR(phys, surface, &fc, fv);
			vkGetPhysicalDeviceSurfacePresentModesKHR(phys, surface, &mc, NULL);
			mv = (VkPresentModeKHR *)malloc(sizeof(VkPresentModeKHR) * mc);
			vkGetPhysicalDeviceSurfacePresentModesKHR(phys, surface, &mc, mv);

			surf_fmt = fv[0];
			for (i = 0; i < fc; ++i) {
				if (fv[i].format == VK_FORMAT_B8G8R8A8_UNORM &&
						fv[i].colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
					surf_fmt = fv[i];
					break;
				}
			}
			present_mode = VK_PRESENT_MODE_FIFO_KHR;
			for (i = 0; i < mc; ++i) {
				if (mv[i] == VK_PRESENT_MODE_MAILBOX_KHR) { present_mode = mv[i]; break; }
			}
			free(fv);
			free(mv);

			if (caps.currentExtent.width != (uint32_t)-1) {
				extent = caps.currentExtent;
			} else {
				extent.width = (uint32_t)width;
				extent.height = (uint32_t)height;
			}

			{
				VkSwapchainCreateInfoKHR sci = {};
				sci.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
				sci.surface = surface;
				sci.minImageCount = caps.minImageCount + 1;
				sci.imageFormat = surf_fmt.format;
				sci.imageColorSpace = surf_fmt.colorSpace;
				sci.imageExtent = extent;
				sci.imageArrayLayers = 1;
				sci.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
				sci.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
				sci.preTransform = caps.currentTransform;
				sci.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
				sci.presentMode = present_mode;
				sci.clipped = VK_TRUE;
				VK_CHECK(vkCreateSwapchainKHR(device, &sci, NULL, &swapchain));
			}

			vkGetSwapchainImagesKHR(device, swapchain, &count, NULL);
			sc_count = count;
			sc_images = (VkImage *)malloc(sizeof(VkImage) * count);
			sc_views = (VkImageView *)malloc(sizeof(VkImageView) * count);
			vkGetSwapchainImagesKHR(device, swapchain, &count, sc_images);
			for (i = 0; i < count; ++i) {
				VkImageViewCreateInfo vci = {};
				vci.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
				vci.image = sc_images[i];
				vci.viewType = VK_IMAGE_VIEW_TYPE_2D;
				vci.format = surf_fmt.format;
				vci.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
				vci.subresourceRange.levelCount = 1;
				vci.subresourceRange.layerCount = 1;
				VK_CHECK(vkCreateImageView(device, &vci, NULL, &sc_views[i]));
			}
		}

		/* ── render pass ─────────────────────────────────────────────── */
		{
			VkAttachmentDescription att = {};
			VkAttachmentReference ref = {};
			VkSubpassDescription sp = {};
			VkSubpassDependency dep = {};
			VkRenderPassCreateInfo rci = {};
			uint32_t i;

			att.format = surf_fmt.format;
			att.samples = VK_SAMPLE_COUNT_1_BIT;
			att.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
			att.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
			att.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
			att.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
			att.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
			att.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

			ref.attachment = 0;
			ref.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

			sp.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
			sp.colorAttachmentCount = 1;
			sp.pColorAttachments = &ref;

			dep.srcSubpass = VK_SUBPASS_EXTERNAL;
			dep.dstSubpass = 0;
			dep.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
			dep.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
			dep.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

			rci.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
			rci.attachmentCount = 1;
			rci.pAttachments = &att;
			rci.subpassCount = 1;
			rci.pSubpasses = &sp;
			rci.dependencyCount = 1;
			rci.pDependencies = &dep;
			VK_CHECK(vkCreateRenderPass(device, &rci, NULL, &rp));

			fbs = (VkFramebuffer *)malloc(sizeof(VkFramebuffer) * sc_count);
			for (i = 0; i < sc_count; ++i) {
				VkFramebufferCreateInfo fci = {};
				fci.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
				fci.renderPass = rp;
				fci.attachmentCount = 1;
				fci.pAttachments = &sc_views[i];
				fci.width = extent.width;
				fci.height = extent.height;
				fci.layers = 1;
				VK_CHECK(vkCreateFramebuffer(device, &fci, NULL, &fbs[i]));
			}
		}

		/* ── pipeline: one module, two entry points ──────────────────── */
		{
			VkShaderModuleCreateInfo smci = {};
			VkPipelineLayoutCreateInfo plci = {};
			VkPipelineVertexInputStateCreateInfo vi = {};
			VkPipelineInputAssemblyStateCreateInfo ia = {};
			VkPipelineRasterizationStateCreateInfo rast = {};
			VkPipelineMultisampleStateCreateInfo ms = {};
			VkPipelineColorBlendAttachmentState cba = {};
			VkPipelineColorBlendStateCreateInfo cb = {};
			VkPipelineViewportStateCreateInfo vp = {};
			VkPipelineDynamicStateCreateInfo dyn = {};
			VkGraphicsPipelineCreateInfo gci = {};
			const VkDynamicState ds[] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };

			smci.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
			smci.codeSize = words * sizeof(aclspv_wrd_t);
			smci.pCode = spirv;
			VK_CHECK(vkCreateShaderModule(device, &smci, NULL, &vs_module));
			VK_CHECK(vkCreateShaderModule(device, &smci, NULL, &fs_module));

			plci.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
			VK_CHECK(vkCreatePipelineLayout(device, &plci, NULL, &layout));

			vi.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

			ia.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
			ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

			rast.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
			rast.polygonMode = VK_POLYGON_MODE_FILL;
			rast.cullMode = VK_CULL_MODE_NONE;
			rast.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
			rast.lineWidth = 1.0f;

			ms.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
			ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

			cba.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
				VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
			cba.blendEnable = VK_FALSE;

			cb.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
			cb.attachmentCount = 1;
			cb.pAttachments = &cba;

			vp.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
			vp.viewportCount = 1;
			vp.scissorCount = 1;

			dyn.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
			dyn.dynamicStateCount = 2;
			dyn.pDynamicStates = ds;

			stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
			stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
			stages[0].module = vs_module;
			stages[0].pName = "vs_main";
			stages[1] = stages[0];
			stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
			stages[1].module = fs_module;
			stages[1].pName = "fs_main";

			gci.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
			gci.stageCount = 2;
			gci.pStages = stages;
			gci.pVertexInputState = &vi;
			gci.pInputAssemblyState = &ia;
			gci.pRasterizationState = &rast;
			gci.pMultisampleState = &ms;
			gci.pColorBlendState = &cb;
			gci.pViewportState = &vp;
			gci.pDynamicState = &dyn;
			gci.layout = layout;
			gci.renderPass = rp;
			gci.subpass = 0;
			VK_CHECK(vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &gci, NULL, &pipeline));
		}

		/* ── command pool, buffers, sync ─────────────────────────────── */
		{
			uint32_t count = sc_count;
			uint32_t i;
			VkCommandPoolCreateInfo cpci = {};
			VkCommandBufferAllocateInfo cbai = {};
			VkSemaphoreCreateInfo sci = {};
			VkFenceCreateInfo fci = {};

			cpci.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
			cpci.queueFamilyIndex = qf;
			cpci.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
			VK_CHECK(vkCreateCommandPool(device, &cpci, NULL, &pool));

			cmds = (VkCommandBuffer *)malloc(sizeof(VkCommandBuffer) * count);
			cbai.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
			cbai.commandPool = pool;
			cbai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
			cbai.commandBufferCount = count;
			VK_CHECK(vkAllocateCommandBuffers(device, &cbai, cmds));

			sem_avail = (VkSemaphore *)malloc(sizeof(VkSemaphore) * count);
			sem_done = (VkSemaphore *)malloc(sizeof(VkSemaphore) * count);
			fences = (VkFence *)malloc(sizeof(VkFence) * count);
			sci.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
			fci.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
			fci.flags = VK_FENCE_CREATE_SIGNALED_BIT;
			for (i = 0; i < count; ++i) {
				VK_CHECK(vkCreateSemaphore(device, &sci, NULL, &sem_avail[i]));
				VK_CHECK(vkCreateSemaphore(device, &sci, NULL, &sem_done[i]));
				VK_CHECK(vkCreateFence(device, &fci, NULL, &fences[i]));
			}
		}

		/* ── render loop ─────────────────────────────────────────────── */
		{
			uint32_t frame = 0;
			const uint32_t count = sc_count;

			while (!glfwWindowShouldClose(window)) {
				uint32_t img_idx = 0;
				VkCommandBuffer cmd = cmds[frame];
				VkClearValue clear = {};
				VkRenderPassBeginInfo rbi = {};
				VkViewport vpv = {};
				VkRect2D sc = {};
				VkCommandBufferBeginInfo cbbi = {};
				VkSemaphore wait[1], signal[1];
				VkPipelineStageFlags wait_stage[1] = { VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT };
				VkSubmitInfo sub = {};
				VkPresentInfoKHR pres = {};
				VkResult acq;

				glfwPollEvents();
				if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) glfwSetWindowShouldClose(window, 1);
				if (glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS) glfwSetWindowShouldClose(window, 1);

				vkWaitForFences(device, 1, &fences[frame], VK_TRUE, UINT64_MAX);
				acq = vkAcquireNextImageKHR(device, swapchain, UINT64_MAX, sem_avail[frame], VK_NULL_HANDLE, &img_idx);
				if (acq == VK_ERROR_OUT_OF_DATE_KHR) { break; }
				VK_CHECK(acq);
				vkResetFences(device, 1, &fences[frame]);

				cbbi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
				VK_CHECK(vkBeginCommandBuffer(cmd, &cbbi));

				clear.color.float32[0] = 0.f;
				clear.color.float32[1] = 0.f;
				clear.color.float32[2] = 0.f;
				clear.color.float32[3] = 1.f;
				rbi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
				rbi.renderPass = rp;
				rbi.framebuffer = fbs[img_idx];
				rbi.renderArea.extent = extent;
				rbi.clearValueCount = 1;
				rbi.pClearValues = &clear;
				vkCmdBeginRenderPass(cmd, &rbi, VK_SUBPASS_CONTENTS_INLINE);

				vpv.width = (float)extent.width;
				vpv.height = (float)extent.height;
				vpv.maxDepth = 1.0f;
				vkCmdSetViewport(cmd, 0, 1, &vpv);
				sc.extent = extent;
				vkCmdSetScissor(cmd, 0, 1, &sc);

				vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
				vkCmdDraw(cmd, 3, 1, 0, 0);   /* the full-screen triangle */

				vkCmdEndRenderPass(cmd);
				VK_CHECK(vkEndCommandBuffer(cmd));

				wait[0] = sem_avail[frame];
				signal[0] = sem_done[frame];
				sub.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
				sub.waitSemaphoreCount = 1;
				sub.pWaitSemaphores = wait;
				sub.pWaitDstStageMask = wait_stage;
				sub.commandBufferCount = 1;
				sub.pCommandBuffers = &cmd;
				sub.signalSemaphoreCount = 1;
				sub.pSignalSemaphores = signal;
				VK_CHECK(vkQueueSubmit(queue, 1, &sub, fences[frame]));

				pres.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
				pres.waitSemaphoreCount = 1;
				pres.pWaitSemaphores = signal;
				pres.swapchainCount = 1;
				pres.pSwapchains = &swapchain;
				pres.pImageIndices = &img_idx;
				VK_CHECK(vkQueuePresentKHR(queue, &pres));

				frame = (frame + 1) % count;
			}
		}

		vkDeviceWaitIdle(device);

		/* ── teardown ────────────────────────────────────────────────── */
		{
			uint32_t i;
			for (i = 0; i < sc_count; ++i) {
				vkDestroyFence(device, fences[i], NULL);
				vkDestroySemaphore(device, sem_avail[i], NULL);
				vkDestroySemaphore(device, sem_done[i], NULL);
			}
			vkFreeCommandBuffers(device, pool, sc_count, cmds);
			vkDestroyCommandPool(device, pool, NULL);
			for (i = 0; i < sc_count; ++i) vkDestroyFramebuffer(device, fbs[i], NULL);
		}
		vkDestroyPipeline(device, pipeline, NULL);
		vkDestroyPipelineLayout(device, layout, NULL);
		vkDestroyRenderPass(device, rp, NULL);
		vkDestroyShaderModule(device, vs_module, NULL);
		vkDestroyShaderModule(device, fs_module, NULL);
		vkDestroySwapchainKHR(device, swapchain, NULL);
		{
			uint32_t i;
			for (i = 0; i < sc_count; ++i) vkDestroyImageView(device, sc_views[i], NULL);
		}
		vkDestroySurfaceKHR(instance, surface, NULL);
		vkDestroyDevice(device, NULL);
		vkDestroyInstance(instance, NULL);
		glfwDestroyWindow(window);
	}

	glfwTerminate();
	free(spirv);
	return EXIT_SUCCESS;
}
