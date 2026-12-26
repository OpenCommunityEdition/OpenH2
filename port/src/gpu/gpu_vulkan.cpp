/* ---------- headers */

#include "gpu_sdl.h"
#include "rasterizer/rasterizer_preinitialize.h"

#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>
#include <SDL3/SDL_vulkan.h>

/* ---------- constants */

#define INSTANCE_FUNCTIONS(F) \
	F(DestroyInstance) \
	F(EnumeratePhysicalDevices) \
	F(GetPhysicalDeviceProperties) \
	F(GetPhysicalDeviceQueueFamilyProperties) \
	F(GetPhysicalDeviceSurfaceSupportKHR) \
	F(GetPhysicalDeviceSurfaceCapabilitiesKHR) \
	F(GetPhysicalDeviceSurfaceFormatsKHR) \
	F(GetPhysicalDeviceSurfacePresentModesKHR) \
	F(CreateDevice) \
	F(GetDeviceProcAddr)

#define DEVICE_FUNCTIONS(F) \
	F(DestroyDevice) \
	F(GetDeviceQueue) \
	F(DeviceWaitIdle) \
	F(CreateFence) \
	F(DestroyFence) \
	F(WaitForFences) \
	F(ResetFences) \
	F(CreateSwapchainKHR) \
	F(DestroySwapchainKHR) \
	F(GetSwapchainImagesKHR) \
	F(AcquireNextImageKHR) \
	F(CreateSemaphore) \
	F(DestroySemaphore) \
	F(CreateCommandPool) \
	F(DestroyCommandPool) \
	F(AllocateCommandBuffers) \
	F(ResetCommandPool) \
	F(BeginCommandBuffer) \
	F(EndCommandBuffer) \
	F(CmdPipelineBarrier) \
	F(CmdClearColorImage) \
	F(QueueSubmit) \
	F(QueuePresentKHR)

/* ---------- types */

struct s_swapchain
{
	VkSwapchainKHR handle;
	VkExtent2D extent;
	uint32_t image_count;
	VkImage *images;
	VkSemaphore *ready;
	bool resize;
};

/* ---------- globals */

#define DECLARE(name) static PFN_vk##name vk##name;
INSTANCE_FUNCTIONS(DECLARE)
DEVICE_FUNCTIONS(DECLARE)
#undef DECLARE

static struct
{
	VkInstance instance;
	VkSurfaceKHR surface;
	VkPhysicalDevice physical_device;
	VkDevice device;
	VkQueue queue;
	VkCommandPool pool;
	VkCommandBuffer commands;
	VkSemaphore acquired;
	VkFence submitted;
	bool immediate;
} gpu;

static s_swapchain swapchain;

/* ---------- private code */

static bool check_result(VkResult result, char const *operation)
{
	if (result != VK_SUCCESS)
		return SDL_SetError("%s returned VkResult %d", operation, result);
	return true;
}

#define CHECK(call) if (!check_result(call, #call)) return false

static bool instance_new(SDL_Window *window)
{
	auto loader = reinterpret_cast<PFN_vkGetInstanceProcAddr>(SDL_Vulkan_GetVkGetInstanceProcAddr());
	if (!loader)
		return SDL_SetError("Vulkan loader unavailable");
	auto create = reinterpret_cast<PFN_vkCreateInstance>(loader(NULL, "vkCreateInstance"));
	if (!create)
		return SDL_SetError("Vulkan loader has no vkCreateInstance");

	VkApplicationInfo application = {};
	application.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
	application.pApplicationName = "OpenH2";
	application.apiVersion = VK_API_VERSION_1_3;
	VkInstanceCreateInfo info = {};
	info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
	info.pApplicationInfo = &application;
	info.ppEnabledExtensionNames = SDL_Vulkan_GetInstanceExtensions(&info.enabledExtensionCount);
	if (!info.ppEnabledExtensionNames)
		return false;
	CHECK(create(&info, NULL, &gpu.instance));

#define LOAD(name) \
	vk##name = reinterpret_cast<PFN_vk##name>(loader(gpu.instance, "vk" #name)); \
	if (!vk##name) return SDL_SetError("Missing Vulkan instance function vk" #name);
	INSTANCE_FUNCTIONS(LOAD)
#undef LOAD
	return SDL_Vulkan_CreateSurface(window, gpu.instance, NULL, &gpu.surface);
}

static bool find_queue_family(VkPhysicalDevice device, uint32_t *family)
{
	uint32_t count = 0;
	vkGetPhysicalDeviceQueueFamilyProperties(device, &count, NULL);
	auto properties = SDL_stack_alloc(VkQueueFamilyProperties, count);
	if (!properties)
		return false;
	vkGetPhysicalDeviceQueueFamilyProperties(device, &count, properties);
	bool found = false;
	for (uint32_t i = 0; i < count; i++)
	{
		VkBool32 present = VK_FALSE;
		if ((properties[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) &&
			vkGetPhysicalDeviceSurfaceSupportKHR(device, i, gpu.surface, &present) == VK_SUCCESS && present)
		{
			*family = i;
			found = true;
			break;
		}
	}
	SDL_stack_free(properties);
	return found;
}

static bool device_new(uint32_t *family)
{
	uint32_t count = 0;
	CHECK(vkEnumeratePhysicalDevices(gpu.instance, &count, NULL));
	if (!count)
		return SDL_SetError("No x86 Vulkan driver reported a physical device");
	auto devices = SDL_stack_alloc(VkPhysicalDevice, count);
	if (!devices)
		return false;
	VkResult result = vkEnumeratePhysicalDevices(gpu.instance, &count, devices);
	if (result == VK_SUCCESS)
	{
		for (uint32_t i = 0; i < count; i++)
		{
			VkPhysicalDeviceProperties properties;
			vkGetPhysicalDeviceProperties(devices[i], &properties);
			if (properties.apiVersion < VK_API_VERSION_1_3 || !find_queue_family(devices[i], family))
				continue;

			float priority = 1.0f;
			VkDeviceQueueCreateInfo queue = {};
			queue.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
			queue.queueFamilyIndex = *family;
			queue.queueCount = 1;
			queue.pQueuePriorities = &priority;
			char const *extension = VK_KHR_SWAPCHAIN_EXTENSION_NAME;
			VkDeviceCreateInfo info = {};
			info.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
			info.queueCreateInfoCount = 1;
			info.pQueueCreateInfos = &queue;
			info.enabledExtensionCount = 1;
			info.ppEnabledExtensionNames = &extension;
			VkDevice device = VK_NULL_HANDLE;
			result = vkCreateDevice(devices[i], &info, NULL, &device);
			if (result == VK_SUCCESS)
			{
				gpu.device = device;
				gpu.physical_device = devices[i];
				SDL_Log("Vulkan device: %s", properties.deviceName);
				break;
			}
		}
	}
	SDL_stack_free(devices);
	if (!gpu.device)
		return SDL_SetError("No x86 Vulkan 1.3 graphics and presentation device (VkResult %d)", result);

#define LOAD(name) \
	vk##name = reinterpret_cast<PFN_vk##name>(vkGetDeviceProcAddr(gpu.device, "vk" #name)); \
	if (!vk##name) return SDL_SetError("Missing Vulkan device function vk" #name);
	DEVICE_FUNCTIONS(LOAD)
#undef LOAD
	vkGetDeviceQueue(gpu.device, *family, 0, &gpu.queue);
	return true;
}

static void swapchain_dispose(void)
{
	if (swapchain.ready)
	{
		for (uint32_t i = 0; i < swapchain.image_count; i++)
			vkDestroySemaphore(gpu.device, swapchain.ready[i], NULL);
	}
	SDL_free(swapchain.ready);
	SDL_free(swapchain.images);
	if (swapchain.handle)
		vkDestroySwapchainKHR(gpu.device, swapchain.handle, NULL);
	swapchain = {};
}

static bool swapchain_new(SDL_Window *window)
{
	int width, height;
	if (!SDL_GetWindowSizeInPixels(window, &width, &height))
		return false;
	if (!width || !height)
		return true;

	VkSurfaceCapabilitiesKHR caps;
	CHECK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(gpu.physical_device, gpu.surface, &caps));
	if (!(caps.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_DST_BIT))
		return SDL_SetError("Surface does not support transfer clears");

	VkExtent2D extent = caps.currentExtent;
	if (extent.width == UINT32_MAX)
	{
		extent.width = SDL_clamp((uint32_t)width, caps.minImageExtent.width, caps.maxImageExtent.width);
		extent.height = SDL_clamp((uint32_t)height, caps.minImageExtent.height, caps.maxImageExtent.height);
	}
	if (!extent.width || !extent.height)
		return true;

	uint32_t count = 1;
	VkSurfaceFormatKHR format;
	VkResult result = vkGetPhysicalDeviceSurfaceFormatsKHR(gpu.physical_device, gpu.surface, &count, &format);
	if (result != VK_SUCCESS && result != VK_INCOMPLETE)
		return check_result(result, "vkGetPhysicalDeviceSurfaceFormatsKHR");
	if (!count)
		return SDL_SetError("Surface has no formats");

	VkSwapchainCreateInfoKHR info = {};
	info.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
	info.surface = gpu.surface;
	info.minImageCount = caps.minImageCount;
	if (!caps.maxImageCount || info.minImageCount < caps.maxImageCount)
		info.minImageCount++;
	info.imageFormat = format.format == VK_FORMAT_UNDEFINED ? VK_FORMAT_B8G8R8A8_UNORM : format.format;
	info.imageColorSpace = format.colorSpace;
	info.imageExtent = extent;
	info.imageArrayLayers = 1;
	info.imageUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT;
	info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
	info.preTransform = caps.currentTransform;
	info.compositeAlpha = (VkCompositeAlphaFlagBitsKHR)(caps.supportedCompositeAlpha & -caps.supportedCompositeAlpha);
	info.presentMode = VK_PRESENT_MODE_FIFO_KHR;
	if (gpu.immediate)
	{
		uint32_t mode_count = 0;
		CHECK(vkGetPhysicalDeviceSurfacePresentModesKHR(gpu.physical_device, gpu.surface, &mode_count, NULL));
		if (!mode_count)
			return SDL_SetError("Surface has no presentation modes");
		VkPresentModeKHR *modes = (VkPresentModeKHR *)SDL_calloc(mode_count, sizeof(VkPresentModeKHR));
		if (!modes)
			return false;
		result = vkGetPhysicalDeviceSurfacePresentModesKHR(gpu.physical_device, gpu.surface, &mode_count, modes);
		if (result == VK_SUCCESS)
		{
			for (uint32_t i = 0; i < mode_count; i++)
				if (modes[i] == VK_PRESENT_MODE_IMMEDIATE_KHR)
					info.presentMode = modes[i];
		}
		SDL_free(modes);
		if (!check_result(result, "vkGetPhysicalDeviceSurfacePresentModesKHR"))
			return false;
	}
	info.clipped = VK_TRUE;

	CHECK(vkDeviceWaitIdle(gpu.device));
	swapchain_dispose();
	CHECK(vkCreateSwapchainKHR(gpu.device, &info, NULL, &swapchain.handle));
	swapchain.extent = extent;
	CHECK(vkGetSwapchainImagesKHR(gpu.device, swapchain.handle, &swapchain.image_count, NULL));
	swapchain.images = (VkImage *)SDL_calloc(swapchain.image_count, sizeof(VkImage));
	swapchain.ready = (VkSemaphore *)SDL_calloc(swapchain.image_count, sizeof(VkSemaphore));
	if (!swapchain.images || !swapchain.ready)
		return false;
	CHECK(vkGetSwapchainImagesKHR(gpu.device, swapchain.handle, &swapchain.image_count, swapchain.images));
	VkSemaphoreCreateInfo semaphore = {};
	semaphore.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
	for (uint32_t i = 0; i < swapchain.image_count; i++)
	{
		CHECK(vkCreateSemaphore(gpu.device, &semaphore, NULL, &swapchain.ready[i]));
	}
	return true;
}

/* ---------- public code */

SDL_Window *vulkan_window_new(int width, int height, bool immediate, bool hidden)
{
	if (gpu.instance)
	{
		SDL_SetError("Vulkan already in use");
		return NULL;
	}
	if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
	{
		SDL_LogError(SDL_LOG_CATEGORY_VIDEO, "Could not initialise video: %s", SDL_GetError());
		return NULL;
	}

	/* SDL owns the loader reference for the lifetime of this window. */
	SDL_WindowFlags flags = SDL_WINDOW_VULKAN;
	if (hidden)
		flags |= SDL_WINDOW_HIDDEN;
	SDL_Window *window = SDL_CreateWindow("OpenH2", width, height, flags);
	gpu.immediate = immediate;
	bool success = window && vulkan_initialize(window) && swapchain_new(window);
	if (success && (!swapchain.handle || swapchain.extent.width != (uint32_t)width ||
		swapchain.extent.height != (uint32_t)height))
		success = SDL_SetError("Expected a %d x %d startup surface", width, height);
	if (success)
		return window;

	SDL_LogError(SDL_LOG_CATEGORY_VIDEO, "Could not create the startup surface: %s", SDL_GetError());
	vulkan_window_delete(window);
	return NULL;
}

void vulkan_window_delete(SDL_Window *window)
{
	vulkan_dispose();
	if (window)
		SDL_DestroyWindow(window);
	SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

bool vulkan_preinitialize(int width, int height, bool *presented)
{
	*presented = false;
	SDL_Window *window = vulkan_window_new(width, height, true, true);
	if (!window)
		return false;
	if (!vulkan_present(window, 0, 0, 0, presented))
		SDL_LogError(SDL_LOG_CATEGORY_VIDEO, "Startup presentation failed: %s", SDL_GetError());
	else if (!*presented)
		SDL_LogWarn(SDL_LOG_CATEGORY_VIDEO, "Skipped startup presentation");
	vulkan_window_delete(window);
	return true;
}

bool vulkan_initialize(SDL_Window *window)
{
	uint32_t family;
	if (!instance_new(window) || !device_new(&family))
		return false;

	VkCommandPoolCreateInfo pool = {};
	pool.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
	pool.queueFamilyIndex = family;
	CHECK(vkCreateCommandPool(gpu.device, &pool, NULL, &gpu.pool));
	VkCommandBufferAllocateInfo commands = {};
	commands.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
	commands.commandPool = gpu.pool;
	commands.commandBufferCount = 1;
	CHECK(vkAllocateCommandBuffers(gpu.device, &commands, &gpu.commands));
	VkSemaphoreCreateInfo semaphore = {};
	semaphore.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
	CHECK(vkCreateSemaphore(gpu.device, &semaphore, NULL, &gpu.acquired));
	VkFenceCreateInfo fence = {};
	fence.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
	fence.flags = VK_FENCE_CREATE_SIGNALED_BIT;
	CHECK(vkCreateFence(gpu.device, &fence, NULL, &gpu.submitted));
	swapchain.resize = true;
	return true;
}

void vulkan_dispose(void)
{
	if (gpu.device)
	{
		if (vkDeviceWaitIdle)
			vkDeviceWaitIdle(gpu.device);
		swapchain_dispose();
		if (gpu.submitted)
			vkDestroyFence(gpu.device, gpu.submitted, NULL);
		if (gpu.acquired)
			vkDestroySemaphore(gpu.device, gpu.acquired, NULL);
		if (gpu.pool)
			vkDestroyCommandPool(gpu.device, gpu.pool, NULL);
		if (vkDestroyDevice)
			vkDestroyDevice(gpu.device, NULL);
	}
	if (gpu.surface)
		SDL_Vulkan_DestroySurface(gpu.instance, gpu.surface, NULL);
	if (gpu.instance && vkDestroyInstance)
		vkDestroyInstance(gpu.instance, NULL);
	gpu = {};
	swapchain = {};
#define CLEAR(name) vk##name = NULL;
	INSTANCE_FUNCTIONS(CLEAR)
	DEVICE_FUNCTIONS(CLEAR)
#undef CLEAR
}

void vulkan_resize(void)
{
	swapchain.resize = true;
}

void vulkan_size(int *width, int *height)
{
	*width = (int)swapchain.extent.width;
	*height = (int)swapchain.extent.height;
}

bool vulkan_present(SDL_Window *window, float red, float green, float blue, bool *presented)
{
	*presented = false;
	if (SDL_GetWindowFlags(window) & SDL_WINDOW_MINIMIZED)
		return true;
	if (swapchain.resize && !swapchain_new(window))
		return false;
	if (swapchain.resize)
		return true;

	/* The command buffer and acquire semaphore belong to one submission.
	   Presentation keeps its own semaphore until the image is acquired again. */
	CHECK(vkWaitForFences(gpu.device, 1, &gpu.submitted, VK_TRUE, 3000000000ULL));
	uint32_t index;
	VkResult result = vkAcquireNextImageKHR(gpu.device, swapchain.handle, 1000000000, gpu.acquired, VK_NULL_HANDLE, &index);
	if (result == VK_ERROR_OUT_OF_DATE_KHR)
	{
		vulkan_resize();
		return true;
	}
	if (result != VK_SUBOPTIMAL_KHR && !check_result(result, "vkAcquireNextImageKHR"))
		return false;
	swapchain.resize = result == VK_SUBOPTIMAL_KHR;

	CHECK(vkResetCommandPool(gpu.device, gpu.pool, 0));
	VkCommandBufferBeginInfo begin = {};
	begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
	begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
	CHECK(vkBeginCommandBuffer(gpu.commands, &begin));

	VkImageMemoryBarrier barrier = {};
	barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
	barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
	barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
	barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	barrier.image = swapchain.images[index];
	barrier.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
	barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
	vkCmdPipelineBarrier(gpu.commands, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
		0, 0, NULL, 0, NULL, 1, &barrier);
	VkClearColorValue color = {{ red, green, blue, 1.0f }};
	vkCmdClearColorImage(gpu.commands, barrier.image, barrier.newLayout, &color, 1, &barrier.subresourceRange);
	barrier.oldLayout = barrier.newLayout;
	barrier.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
	barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
	barrier.dstAccessMask = 0;
	vkCmdPipelineBarrier(gpu.commands, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
		0, 0, NULL, 0, NULL, 1, &barrier);
	CHECK(vkEndCommandBuffer(gpu.commands));

	VkPipelineStageFlags stage = VK_PIPELINE_STAGE_TRANSFER_BIT;
	VkSubmitInfo submit = {};
	submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
	submit.waitSemaphoreCount = 1;
	submit.pWaitSemaphores = &gpu.acquired;
	submit.pWaitDstStageMask = &stage;
	submit.commandBufferCount = 1;
	submit.pCommandBuffers = &gpu.commands;
	submit.signalSemaphoreCount = 1;
	submit.pSignalSemaphores = &swapchain.ready[index];
	CHECK(vkResetFences(gpu.device, 1, &gpu.submitted));
	CHECK(vkQueueSubmit(gpu.queue, 1, &submit, gpu.submitted));

	VkPresentInfoKHR present = {};
	present.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
	present.waitSemaphoreCount = 1;
	present.pWaitSemaphores = &swapchain.ready[index];
	present.swapchainCount = 1;
	present.pSwapchains = &swapchain.handle;
	present.pImageIndices = &index;
	result = vkQueuePresentKHR(gpu.queue, &present);
	*presented = result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR;
	if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR)
	{
		vulkan_resize();
		return true;
	}
	return check_result(result, "vkQueuePresentKHR");
}
