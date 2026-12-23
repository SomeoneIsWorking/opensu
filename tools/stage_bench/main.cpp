// stage_bench: a test game that measures where each frame's time goes, to compare a game shown
// through openSU's stage (a headless Gamescope whose picture openSU copies into its window) with the
// same game straight on the desktop.
//
// It draws one fullscreen triangle whose fragment shader runs `--load` iterations per pixel, so the
// GPU cost per frame is fixed and adjustable (a real game near its limit: 40-60 fps). Per frame it
// records, after `--warmup` seconds:
//   gpu      the frame's GPU time, from timestamp queries around its render pass;
//   wait     CPU time blocked on the frame-in-flight fence (the GPU or the compositor holding us);
//   acquire  CPU time blocked in vkAcquireNextImageKHR (no free swapchain image);
//   present  CPU time in vkQueuePresentKHR;
//   interval time between two frames' starts (1000 / fps).
// A line every 5 s, then one JSON summary (p50/p90/p99 in ms of each, mean fps) on stdout and,
// with --out, in that file. Ends after --seconds or on Escape / window close.
//
// `--compute N` dispatches a compute shader of N iterations first, so a frame has two kinds of work,
// and `--spin MS` keeps the main thread busy that long each frame (what re-harness' frame_cost.py is proven on).
//
// Usage: stage_bench [--seconds 30] [--warmup 3] [--load 64] [--present fifo|mailbox|immediate]
//                    [--compute N] [--spin MS]
//                    [--tag NAME] [--out FILE] [--windowed WxH]
#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#include <vulkan/vulkan.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

const uint32_t kVertSpv[] = {
#include "fullscreen.vert.inc"
};
const uint32_t kFragSpv[] = {
#include "load.frag.inc"
};
const uint32_t kCompSpv[] = {
#include "load.comp.inc"
};

constexpr uint32_t kFramesInFlight = 2;

void check(VkResult result, const char* what) {
	if (result != VK_SUCCESS) {
		throw std::runtime_error(std::string(what) + " failed: " + std::to_string(result));
	}
}

double nowMs() {
	using namespace std::chrono;
	return duration<double, std::milli>(steady_clock::now().time_since_epoch()).count();
}

struct Options {
	double      seconds = 30.0;
	double      warmup  = 3.0;
	uint32_t    load    = 64;
	uint32_t    compute = 0;
	double      spin_ms = 0.0;
	std::string present = "fifo";
	std::string tag     = "run";
	std::string out;
	int         windowed_w = 0;
	int         windowed_h = 0;
};

Options parse(int argc, char** argv) {
	Options options;
	for (int i = 1; i < argc; i++) {
		const std::string arg  = argv[i];
		const auto        next = [&]() -> std::string {
            if (i + 1 >= argc) {
                throw std::runtime_error(arg + " needs a value");
            }
            return argv[++i];
		};
		if (arg == "--seconds") {
			options.seconds = std::stod(next());
		} else if (arg == "--warmup") {
			options.warmup = std::stod(next());
		} else if (arg == "--load") {
			options.load = static_cast<uint32_t>(std::stoul(next()));
		} else if (arg == "--compute") {
			options.compute = static_cast<uint32_t>(std::stoul(next()));
		} else if (arg == "--spin") {
			options.spin_ms = std::stod(next());
		} else if (arg == "--present") {
			options.present = next();
		} else if (arg == "--tag") {
			options.tag = next();
		} else if (arg == "--out") {
			options.out = next();
		} else if (arg == "--windowed") {
			const std::string size = next();
			if (std::sscanf(size.c_str(), "%dx%d", &options.windowed_w, &options.windowed_h) != 2) {
				throw std::runtime_error("--windowed WxH");
			}
		} else {
			throw std::runtime_error("unknown option " + arg);
		}
	}
	return options;
}

struct Series {
	std::vector<double> values;
	void                add(double v) { values.push_back(v); }
	double              pct(double p) const {
        if (values.empty()) {
            return 0.0;
        }
        std::vector<double> sorted = values;
        std::sort(sorted.begin(), sorted.end());
        const auto index = static_cast<size_t>(p * static_cast<double>(sorted.size() - 1));
        return sorted[index];
	}
	std::string json() const {
		char text[160];
		std::snprintf(text, sizeof(text), "{\"p50\": %.3f, \"p90\": %.3f, \"p99\": %.3f}", pct(0.5),
		              pct(0.9), pct(0.99));
		return text;
	}
};

struct Bench {
	Options       options;
	SDL_Window*   window   = nullptr;
	VkInstance    instance = VK_NULL_HANDLE;
	VkSurfaceKHR  surface  = VK_NULL_HANDLE;
	VkPhysicalDevice gpu   = VK_NULL_HANDLE;
	std::string   gpu_name;
	float         timestamp_period = 1.0f;
	VkDevice      device   = VK_NULL_HANDLE;
	uint32_t      queue_family = 0;
	VkQueue       queue    = VK_NULL_HANDLE;

	VkSwapchainKHR             swapchain = VK_NULL_HANDLE;
	VkFormat                   format    = VK_FORMAT_UNDEFINED;
	VkExtent2D                 extent {};
	VkPresentModeKHR           present_mode = VK_PRESENT_MODE_FIFO_KHR;
	std::vector<VkImage>       images;
	std::vector<VkImageView>   views;
	std::vector<VkFramebuffer> framebuffers;
	std::vector<VkSemaphore>   render_done; // one per swapchain image
	VkRenderPass               render_pass = VK_NULL_HANDLE;
	VkPipelineLayout           layout      = VK_NULL_HANDLE;
	VkPipeline                 pipeline    = VK_NULL_HANDLE;
	VkPipelineLayout compute_layout   = VK_NULL_HANDLE;
	VkPipeline       compute_pipeline = VK_NULL_HANDLE;
	VkDescriptorSet  compute_set      = VK_NULL_HANDLE;

	VkCommandPool   pool = VK_NULL_HANDLE;
	VkCommandBuffer commands[kFramesInFlight] {};
	VkSemaphore     acquired[kFramesInFlight] {};
	VkFence         in_flight[kFramesInFlight] {};
	VkQueryPool     queries = VK_NULL_HANDLE;
	bool            query_written[kFramesInFlight] {};

	void createInstance() {
		uint32_t           count = 0;
		const char* const* names = SDL_Vulkan_GetInstanceExtensions(&count);
		if (names == nullptr) {
			throw std::runtime_error(std::string("SDL_Vulkan_GetInstanceExtensions: ") + SDL_GetError());
		}
		VkApplicationInfo app {VK_STRUCTURE_TYPE_APPLICATION_INFO};
		app.pApplicationName = "stage_bench";
		app.apiVersion       = VK_API_VERSION_1_1;
		VkInstanceCreateInfo info {VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
		info.pApplicationInfo        = &app;
		info.enabledExtensionCount   = count;
		info.ppEnabledExtensionNames = names;
		check(vkCreateInstance(&info, nullptr, &instance), "vkCreateInstance");
		if (!SDL_Vulkan_CreateSurface(window, instance, nullptr, &surface)) {
			throw std::runtime_error(std::string("SDL_Vulkan_CreateSurface: ") + SDL_GetError());
		}
	}

	void pickDevice() {
		uint32_t count = 0;
		vkEnumeratePhysicalDevices(instance, &count, nullptr);
		std::vector<VkPhysicalDevice> devices(count);
		vkEnumeratePhysicalDevices(instance, &count, devices.data());
		for (VkPhysicalDevice candidate : devices) {
			uint32_t families = 0;
			vkGetPhysicalDeviceQueueFamilyProperties(candidate, &families, nullptr);
			std::vector<VkQueueFamilyProperties> props(families);
			vkGetPhysicalDeviceQueueFamilyProperties(candidate, &families, props.data());
			for (uint32_t i = 0; i < families; i++) {
				VkBool32 present = VK_FALSE;
				vkGetPhysicalDeviceSurfaceSupportKHR(candidate, i, surface, &present);
				if ((props[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) != 0 && present == VK_TRUE &&
				    props[i].timestampValidBits != 0) {
					VkPhysicalDeviceProperties properties;
					vkGetPhysicalDeviceProperties(candidate, &properties);
					// The first discrete GPU wins; otherwise the first usable one.
					if (gpu == VK_NULL_HANDLE ||
					    properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) {
						gpu              = candidate;
						queue_family     = i;
						gpu_name         = properties.deviceName;
						timestamp_period = properties.limits.timestampPeriod;
					}
					break;
				}
			}
		}
		if (gpu == VK_NULL_HANDLE) {
			throw std::runtime_error("no GPU with a graphics queue that presents to this window");
		}
		const float             priority = 1.0f;
		VkDeviceQueueCreateInfo queue_info {VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
		queue_info.queueFamilyIndex = queue_family;
		queue_info.queueCount       = 1;
		queue_info.pQueuePriorities = &priority;
		const char*        extensions[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};
		VkDeviceCreateInfo info {VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
		info.queueCreateInfoCount    = 1;
		info.pQueueCreateInfos       = &queue_info;
		info.enabledExtensionCount   = 1;
		info.ppEnabledExtensionNames = extensions;
		check(vkCreateDevice(gpu, &info, nullptr, &device), "vkCreateDevice");
		vkGetDeviceQueue(device, queue_family, 0, &queue);
	}

	VkPresentModeKHR wantedMode() const {
		if (options.present == "mailbox") {
			return VK_PRESENT_MODE_MAILBOX_KHR;
		}
		if (options.present == "immediate") {
			return VK_PRESENT_MODE_IMMEDIATE_KHR;
		}
		if (options.present != "fifo") {
			throw std::runtime_error("--present fifo|mailbox|immediate");
		}
		return VK_PRESENT_MODE_FIFO_KHR;
	}

	VkShaderModule module(const uint32_t* code, size_t bytes) {
		VkShaderModuleCreateInfo info {VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
		info.codeSize = bytes;
		info.pCode    = code;
		VkShaderModule result;
		check(vkCreateShaderModule(device, &info, nullptr, &result), "vkCreateShaderModule");
		return result;
	}

	void createSwapchain() {
		VkSurfaceCapabilitiesKHR caps;
		check(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(gpu, surface, &caps), "surface caps");
		uint32_t count = 0;
		vkGetPhysicalDeviceSurfaceFormatsKHR(gpu, surface, &count, nullptr);
		std::vector<VkSurfaceFormatKHR> formats(count);
		vkGetPhysicalDeviceSurfaceFormatsKHR(gpu, surface, &count, formats.data());
		VkSurfaceFormatKHR chosen = formats.front();
		for (const auto& f : formats) {
			if (f.format == VK_FORMAT_B8G8R8A8_UNORM || f.format == VK_FORMAT_R8G8B8A8_UNORM) {
				chosen = f;
				break;
			}
		}
		const VkFormat old_format = format;
		format = chosen.format;

		vkGetPhysicalDeviceSurfacePresentModesKHR(gpu, surface, &count, nullptr);
		std::vector<VkPresentModeKHR> modes(count);
		vkGetPhysicalDeviceSurfacePresentModesKHR(gpu, surface, &count, modes.data());
		const VkPresentModeKHR wanted = wantedMode();
		present_mode = std::find(modes.begin(), modes.end(), wanted) != modes.end()
		                   ? wanted
		                   : VK_PRESENT_MODE_FIFO_KHR;

		if (caps.currentExtent.width != UINT32_MAX) {
			extent = caps.currentExtent;
		} else {
			int w = 0;
			int h = 0;
			SDL_GetWindowSizeInPixels(window, &w, &h);
			extent = {static_cast<uint32_t>(w), static_cast<uint32_t>(h)};
		}
		uint32_t image_count = caps.minImageCount + 1;
		if (caps.maxImageCount != 0) {
			image_count = std::min(image_count, caps.maxImageCount);
		}
		VkSwapchainCreateInfoKHR info {VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
		info.surface          = surface;
		info.minImageCount    = image_count;
		info.imageFormat      = chosen.format;
		info.imageColorSpace  = chosen.colorSpace;
		info.imageExtent      = extent;
		info.imageArrayLayers = 1;
		info.imageUsage       = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
		info.preTransform     = caps.currentTransform;
		info.compositeAlpha   = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
		info.presentMode      = present_mode;
		info.clipped          = VK_TRUE;
		info.oldSwapchain     = swapchain;
		VkSwapchainKHR next;
		check(vkCreateSwapchainKHR(device, &info, nullptr, &next), "vkCreateSwapchainKHR");
		destroySwapchainObjects();
		if (swapchain != VK_NULL_HANDLE) {
			vkDestroySwapchainKHR(device, swapchain, nullptr);
		}
		swapchain = next;

		vkGetSwapchainImagesKHR(device, swapchain, &count, nullptr);
		images.resize(count);
		vkGetSwapchainImagesKHR(device, swapchain, &count, images.data());

		if (render_pass == VK_NULL_HANDLE || old_format != format) {
			destroyPipeline();
			createPipeline();
		}
		for (VkImage image : images) {
			VkImageViewCreateInfo view {VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
			view.image            = image;
			view.viewType         = VK_IMAGE_VIEW_TYPE_2D;
			view.format           = format;
			view.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
			VkImageView v;
			check(vkCreateImageView(device, &view, nullptr, &v), "vkCreateImageView");
			views.push_back(v);
			VkFramebufferCreateInfo fb {VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
			fb.renderPass      = render_pass;
			fb.attachmentCount = 1;
			fb.pAttachments    = &v;
			fb.width           = extent.width;
			fb.height          = extent.height;
			fb.layers          = 1;
			VkFramebuffer f;
			check(vkCreateFramebuffer(device, &fb, nullptr, &f), "vkCreateFramebuffer");
			framebuffers.push_back(f);
			VkSemaphoreCreateInfo semaphore {VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
			VkSemaphore s;
			check(vkCreateSemaphore(device, &semaphore, nullptr, &s), "vkCreateSemaphore");
			render_done.push_back(s);
		}
	}

	void destroySwapchainObjects() {
		for (VkFramebuffer f : framebuffers) {
			vkDestroyFramebuffer(device, f, nullptr);
		}
		for (VkImageView v : views) {
			vkDestroyImageView(device, v, nullptr);
		}
		for (VkSemaphore s : render_done) {
			vkDestroySemaphore(device, s, nullptr);
		}
		framebuffers.clear();
		views.clear();
		render_done.clear();
	}

	void createPipeline() {
		VkAttachmentDescription color {};
		color.format         = format;
		color.samples        = VK_SAMPLE_COUNT_1_BIT;
		color.loadOp         = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
		color.storeOp        = VK_ATTACHMENT_STORE_OP_STORE;
		color.stencilLoadOp  = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
		color.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
		color.initialLayout  = VK_IMAGE_LAYOUT_UNDEFINED;
		color.finalLayout    = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
		VkAttachmentReference ref {0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
		VkSubpassDescription  subpass {};
		subpass.pipelineBindPoint    = VK_PIPELINE_BIND_POINT_GRAPHICS;
		subpass.colorAttachmentCount = 1;
		subpass.pColorAttachments    = &ref;
		// The acquired image may still be read by the presentation engine until the semaphore.
		VkSubpassDependency dependency {};
		dependency.srcSubpass    = VK_SUBPASS_EXTERNAL;
		dependency.dstSubpass    = 0;
		dependency.srcStageMask  = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
		dependency.dstStageMask  = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
		dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
		VkRenderPassCreateInfo pass {VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
		pass.attachmentCount = 1;
		pass.pAttachments    = &color;
		pass.subpassCount    = 1;
		pass.pSubpasses      = &subpass;
		pass.dependencyCount = 1;
		pass.pDependencies   = &dependency;
		check(vkCreateRenderPass(device, &pass, nullptr, &render_pass), "vkCreateRenderPass");

		VkPushConstantRange push {VK_SHADER_STAGE_FRAGMENT_BIT, 0, 16};
		VkPipelineLayoutCreateInfo layout_info {VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
		layout_info.pushConstantRangeCount = 1;
		layout_info.pPushConstantRanges    = &push;
		check(vkCreatePipelineLayout(device, &layout_info, nullptr, &layout), "vkCreatePipelineLayout");

		VkShaderModule vert = module(kVertSpv, sizeof(kVertSpv));
		VkShaderModule frag = module(kFragSpv, sizeof(kFragSpv));
		VkPipelineShaderStageCreateInfo stages[2] {};
		stages[0].sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
		stages[0].stage  = VK_SHADER_STAGE_VERTEX_BIT;
		stages[0].module = vert;
		stages[0].pName  = "main";
		stages[1].sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
		stages[1].stage  = VK_SHADER_STAGE_FRAGMENT_BIT;
		stages[1].module = frag;
		stages[1].pName  = "main";
		VkPipelineVertexInputStateCreateInfo   vertex_input {VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
		VkPipelineInputAssemblyStateCreateInfo assembly {VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
		assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
		VkPipelineViewportStateCreateInfo viewport {VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
		viewport.viewportCount = 1;
		viewport.scissorCount  = 1;
		VkPipelineRasterizationStateCreateInfo raster {VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
		raster.polygonMode = VK_POLYGON_MODE_FILL;
		raster.cullMode    = VK_CULL_MODE_NONE;
		raster.lineWidth   = 1.0f;
		VkPipelineMultisampleStateCreateInfo multisample {VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
		multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
		VkPipelineColorBlendAttachmentState blend_attachment {};
		blend_attachment.colorWriteMask = 0xF;
		VkPipelineColorBlendStateCreateInfo blend {VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
		blend.attachmentCount = 1;
		blend.pAttachments    = &blend_attachment;
		const VkDynamicState dynamic_states[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
		VkPipelineDynamicStateCreateInfo dynamic {VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
		dynamic.dynamicStateCount = 2;
		dynamic.pDynamicStates    = dynamic_states;
		VkGraphicsPipelineCreateInfo info {VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
		info.stageCount          = 2;
		info.pStages             = stages;
		info.pVertexInputState   = &vertex_input;
		info.pInputAssemblyState = &assembly;
		info.pViewportState      = &viewport;
		info.pRasterizationState = &raster;
		info.pMultisampleState   = &multisample;
		info.pColorBlendState    = &blend;
		info.pDynamicState       = &dynamic;
		info.layout              = layout;
		info.renderPass          = render_pass;
		check(vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &info, nullptr, &pipeline),
		      "vkCreateGraphicsPipelines");
		vkDestroyShaderModule(device, vert, nullptr);
		vkDestroyShaderModule(device, frag, nullptr);
	}

	void createCompute() {
		VkBuffer           buffer = VK_NULL_HANDLE;
		VkBufferCreateInfo buffer_info {VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
		buffer_info.size  = 256;
		buffer_info.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
		check(vkCreateBuffer(device, &buffer_info, nullptr, &buffer), "vkCreateBuffer");
		VkMemoryRequirements needs {};
		vkGetBufferMemoryRequirements(device, buffer, &needs);
		uint32_t type = 0;
		while ((needs.memoryTypeBits >> type & 1) == 0) {
			type++;
		}
		VkMemoryAllocateInfo memory_info {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
		memory_info.allocationSize  = needs.size;
		memory_info.memoryTypeIndex = type;
		VkDeviceMemory memory       = VK_NULL_HANDLE;
		check(vkAllocateMemory(device, &memory_info, nullptr, &memory), "vkAllocateMemory");
		check(vkBindBufferMemory(device, buffer, memory, 0), "vkBindBufferMemory");
		const VkDescriptorSetLayoutBinding binding {0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT,
		                                            nullptr};
		VkDescriptorSetLayoutCreateInfo set_info {VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
		set_info.bindingCount            = 1;
		set_info.pBindings               = &binding;
		VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
		check(vkCreateDescriptorSetLayout(device, &set_info, nullptr, &set_layout), "vkCreateDescriptorSetLayout");
		const VkDescriptorPoolSize size {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1};
		VkDescriptorPoolCreateInfo set_pool_info {VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
		set_pool_info.maxSets       = 1;
		set_pool_info.poolSizeCount = 1;
		set_pool_info.pPoolSizes    = &size;
		VkDescriptorPool set_pool   = VK_NULL_HANDLE;
		check(vkCreateDescriptorPool(device, &set_pool_info, nullptr, &set_pool), "vkCreateDescriptorPool");
		VkDescriptorSetAllocateInfo set_alloc {VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
		set_alloc.descriptorPool     = set_pool;
		set_alloc.descriptorSetCount = 1;
		set_alloc.pSetLayouts        = &set_layout;
		check(vkAllocateDescriptorSets(device, &set_alloc, &compute_set), "vkAllocateDescriptorSets");
		const VkDescriptorBufferInfo whole {buffer, 0, VK_WHOLE_SIZE};
		VkWriteDescriptorSet write {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
		write.dstSet          = compute_set;
		write.descriptorCount = 1;
		write.descriptorType  = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
		write.pBufferInfo     = &whole;
		vkUpdateDescriptorSets(device, 1, &write, 0, nullptr);
		VkPushConstantRange push {VK_SHADER_STAGE_COMPUTE_BIT, 0, 4};
		VkPipelineLayoutCreateInfo layout_info {VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
		layout_info.pushConstantRangeCount = 1;
		layout_info.pPushConstantRanges    = &push;
		layout_info.setLayoutCount         = 1;
		layout_info.pSetLayouts            = &set_layout;
		check(vkCreatePipelineLayout(device, &layout_info, nullptr, &compute_layout), "vkCreatePipelineLayout");
		VkComputePipelineCreateInfo info {VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
		info.stage.sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
		info.stage.stage  = VK_SHADER_STAGE_COMPUTE_BIT;
		info.stage.module = module(kCompSpv, sizeof(kCompSpv));
		info.stage.pName  = "main";
		info.layout       = compute_layout;
		check(vkCreateComputePipelines(device, VK_NULL_HANDLE, 1, &info, nullptr, &compute_pipeline),
		      "vkCreateComputePipelines");
	}

	void destroyPipeline() {
		if (pipeline != VK_NULL_HANDLE) {
			vkDestroyPipeline(device, pipeline, nullptr);
			vkDestroyPipelineLayout(device, layout, nullptr);
			vkDestroyRenderPass(device, render_pass, nullptr);
		}
		pipeline    = VK_NULL_HANDLE;
		layout      = VK_NULL_HANDLE;
		render_pass = VK_NULL_HANDLE;
	}

	void createFrames() {
		VkCommandPoolCreateInfo pool_info {VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
		pool_info.flags            = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
		pool_info.queueFamilyIndex = queue_family;
		check(vkCreateCommandPool(device, &pool_info, nullptr, &pool), "vkCreateCommandPool");
		VkCommandBufferAllocateInfo alloc {VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
		alloc.commandPool        = pool;
		alloc.level              = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
		alloc.commandBufferCount = kFramesInFlight;
		check(vkAllocateCommandBuffers(device, &alloc, commands), "vkAllocateCommandBuffers");
		for (uint32_t i = 0; i < kFramesInFlight; i++) {
			VkSemaphoreCreateInfo semaphore {VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
			check(vkCreateSemaphore(device, &semaphore, nullptr, &acquired[i]), "vkCreateSemaphore");
			VkFenceCreateInfo fence {VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
			fence.flags = VK_FENCE_CREATE_SIGNALED_BIT;
			check(vkCreateFence(device, &fence, nullptr, &in_flight[i]), "vkCreateFence");
		}
		VkQueryPoolCreateInfo query {VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO};
		query.queryType  = VK_QUERY_TYPE_TIMESTAMP;
		query.queryCount = kFramesInFlight * 2;
		check(vkCreateQueryPool(device, &query, nullptr, &queries), "vkCreateQueryPool");
	}

	void record(uint32_t slot, uint32_t image, float time_s) {
		VkCommandBuffer cb = commands[slot];
		vkResetCommandBuffer(cb, 0);
		VkCommandBufferBeginInfo begin {VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
		begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
		check(vkBeginCommandBuffer(cb, &begin), "vkBeginCommandBuffer");
		vkCmdResetQueryPool(cb, queries, slot * 2, 2);
		vkCmdWriteTimestamp(cb, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, queries, slot * 2);
		if (options.compute > 0) {
			vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, compute_pipeline);
			vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, compute_layout, 0, 1, &compute_set, 0, nullptr);
			vkCmdPushConstants(cb, compute_layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, 4, &options.compute);
			vkCmdDispatch(cb, 240, 135, 1);
			VkMemoryBarrier barrier {VK_STRUCTURE_TYPE_MEMORY_BARRIER};
			vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_ALL_GRAPHICS_BIT, 0, 1,
			                     &barrier, 0, nullptr, 0, nullptr);
		}
		VkRenderPassBeginInfo pass {VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
		pass.renderPass  = render_pass;
		pass.framebuffer = framebuffers[image];
		pass.renderArea  = {{0, 0}, extent};
		vkCmdBeginRenderPass(cb, &pass, VK_SUBPASS_CONTENTS_INLINE);
		vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
		VkViewport viewport {0, 0, static_cast<float>(extent.width), static_cast<float>(extent.height), 0, 1};
		VkRect2D   scissor {{0, 0}, extent};
		vkCmdSetViewport(cb, 0, 1, &viewport);
		vkCmdSetScissor(cb, 0, 1, &scissor);
		struct {
			float    time;
			uint32_t load;
			float    width;
			float    height;
		} push {time_s, options.load, static_cast<float>(extent.width), static_cast<float>(extent.height)};
		vkCmdPushConstants(cb, layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(push), &push);
		vkCmdDraw(cb, 3, 1, 0, 0);
		vkCmdEndRenderPass(cb);
		vkCmdWriteTimestamp(cb, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, queries, slot * 2 + 1);
		check(vkEndCommandBuffer(cb), "vkEndCommandBuffer");
	}

	int run() {
		if (!SDL_Init(SDL_INIT_VIDEO)) {
			throw std::runtime_error(std::string("SDL_Init: ") + SDL_GetError());
		}
		const bool windowed = options.windowed_w > 0;
		// Fullscreen at the display's own size: on Wayland the surface has no fixed extent, so the
		// swapchain takes the window's size, which must already be the screen's.
		int width  = options.windowed_w;
		int height = options.windowed_h;
		if (!windowed) {
			const SDL_DisplayMode* mode = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay());
			if (mode == nullptr) {
				throw std::runtime_error(std::string("SDL_GetDesktopDisplayMode: ") + SDL_GetError());
			}
			width  = mode->w;
			height = mode->h;
		}
		// High pixel density: under a scaled desktop the mode is in scaled units, and the picture
		// must be the screen's own pixels on both sides of the comparison.
		window = SDL_CreateWindow("stage_bench", width, height,
		                          SDL_WINDOW_VULKAN | SDL_WINDOW_HIGH_PIXEL_DENSITY |
		                              (windowed ? 0 : SDL_WINDOW_FULLSCREEN));
		if (window == nullptr) {
			throw std::runtime_error(std::string("SDL_CreateWindow: ") + SDL_GetError());
		}
		SDL_SyncWindow(window);
		createInstance();
		pickDevice();
		createSwapchain();
		createFrames();
		if (options.compute > 0) {
			createCompute();
		}
		std::fprintf(stderr, "stage_bench %s: %s, %ux%u, present %s, load %u, video driver %s\n",
		             options.tag.c_str(), gpu_name.c_str(), extent.width, extent.height,
		             present_mode == VK_PRESENT_MODE_MAILBOX_KHR     ? "mailbox"
		             : present_mode == VK_PRESENT_MODE_IMMEDIATE_KHR ? "immediate"
		                                                             : "fifo",
		             options.load, SDL_GetCurrentVideoDriver());

		Series gpu_ms, wait_ms, acquire_ms, present_ms, interval_ms;
		const double start       = nowMs();
		double       last_frame  = 0.0;
		double       next_report = start + 5000.0;
		uint64_t     frame       = 0;
		uint64_t     measured    = 0;
		bool         running     = true;
		while (running) {
			SDL_Event event;
			while (SDL_PollEvent(&event)) {
				if (event.type == SDL_EVENT_QUIT ||
				    (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE)) {
					running = false;
				}
			}
			const double frame_start = nowMs();
			const double elapsed     = (frame_start - start) / 1000.0;
			if (elapsed >= options.seconds) {
				break;
			}
			while (nowMs() - frame_start < options.spin_ms) {
			}
			const bool     measuring = elapsed >= options.warmup;
			const uint32_t slot      = static_cast<uint32_t>(frame % kFramesInFlight);

			double t = nowMs();
			vkWaitForFences(device, 1, &in_flight[slot], VK_TRUE, UINT64_MAX);
			const double waited = nowMs() - t;
			if (query_written[slot]) {
				uint64_t stamps[2];
				if (vkGetQueryPoolResults(device, queries, slot * 2, 2, sizeof(stamps), stamps,
				                          sizeof(uint64_t), VK_QUERY_RESULT_64_BIT) == VK_SUCCESS &&
				    measuring) {
					gpu_ms.add(static_cast<double>(stamps[1] - stamps[0]) * timestamp_period / 1e6);
				}
			}

			uint32_t image = 0;
			t = nowMs();
			VkResult acquired_result = vkAcquireNextImageKHR(device, swapchain, UINT64_MAX,
			                                                 acquired[slot], VK_NULL_HANDLE, &image);
			const double acquiring = nowMs() - t;
			if (acquired_result == VK_ERROR_OUT_OF_DATE_KHR) {
				vkDeviceWaitIdle(device);
				createSwapchain();
				continue;
			}
			if (acquired_result != VK_SUBOPTIMAL_KHR) {
				check(acquired_result, "vkAcquireNextImageKHR");
			}
			vkResetFences(device, 1, &in_flight[slot]);
			record(slot, image, static_cast<float>(elapsed));
			const VkPipelineStageFlags wait_stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
			VkSubmitInfo submit {VK_STRUCTURE_TYPE_SUBMIT_INFO};
			submit.waitSemaphoreCount   = 1;
			submit.pWaitSemaphores      = &acquired[slot];
			submit.pWaitDstStageMask    = &wait_stage;
			submit.commandBufferCount   = 1;
			submit.pCommandBuffers      = &commands[slot];
			submit.signalSemaphoreCount = 1;
			submit.pSignalSemaphores    = &render_done[image];
			check(vkQueueSubmit(queue, 1, &submit, in_flight[slot]), "vkQueueSubmit");
			query_written[slot] = true;

			VkPresentInfoKHR present {VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
			present.waitSemaphoreCount = 1;
			present.pWaitSemaphores    = &render_done[image];
			present.swapchainCount     = 1;
			present.pSwapchains        = &swapchain;
			present.pImageIndices      = &image;
			t = nowMs();
			const VkResult presented = vkQueuePresentKHR(queue, &present);
			const double   presenting = nowMs() - t;
			if (presented == VK_ERROR_OUT_OF_DATE_KHR || presented == VK_SUBOPTIMAL_KHR) {
				vkDeviceWaitIdle(device);
				createSwapchain();
			} else {
				check(presented, "vkQueuePresentKHR");
			}

			if (measuring) {
				wait_ms.add(waited);
				acquire_ms.add(acquiring);
				present_ms.add(presenting);
				if (last_frame > 0.0) {
					interval_ms.add(frame_start - last_frame);
				}
				measured++;
			}
			last_frame = frame_start;
			frame++;
			if (frame_start >= next_report) {
				next_report += 5000.0;
				std::fprintf(stderr,
				             "  %5.1f s: %.1f fps | gpu p50 %.2f ms | wait p50 %.2f | acquire p50 %.2f | "
				             "present p50 %.2f\n",
				             elapsed, interval_ms.values.empty() ? 0.0 : 1000.0 / interval_ms.pct(0.5),
				             gpu_ms.pct(0.5), wait_ms.pct(0.5), acquire_ms.pct(0.5), present_ms.pct(0.5));
			}
		}
		vkDeviceWaitIdle(device);

		double mean_interval = 0.0;
		for (double v : interval_ms.values) {
			mean_interval += v;
		}
		mean_interval = interval_ms.values.empty() ? 0.0 : mean_interval / interval_ms.values.size();
		char head[512];
		std::snprintf(head, sizeof(head),
		              "{\"tag\": \"%s\", \"gpu\": \"%s\", \"size\": \"%ux%u\", \"present\": \"%s\", "
		              "\"load\": %u, \"video_driver\": \"%s\", \"frames\": %llu, \"fps_mean\": %.2f",
		              options.tag.c_str(), gpu_name.c_str(), extent.width, extent.height,
		              options.present.c_str(), options.load, SDL_GetCurrentVideoDriver(),
		              static_cast<unsigned long long>(measured),
		              mean_interval > 0.0 ? 1000.0 / mean_interval : 0.0);
		const std::string summary = std::string(head) + ", \"gpu_ms\": " + gpu_ms.json() +
		                            ", \"wait_ms\": " + wait_ms.json() +
		                            ", \"acquire_ms\": " + acquire_ms.json() +
		                            ", \"present_ms\": " + present_ms.json() +
		                            ", \"interval_ms\": " + interval_ms.json() + "}";
		std::printf("%s\n", summary.c_str());
		if (!options.out.empty()) {
			std::ofstream(options.out) << summary << "\n";
		}
		return 0;
	}
};

} // namespace

int main(int argc, char** argv) {
	try {
		Bench bench;
		bench.options = parse(argc, argv);
		return bench.run();
	} catch (const std::exception& error) {
		std::fprintf(stderr, "stage_bench: %s\n", error.what());
		return 1;
	}
}
