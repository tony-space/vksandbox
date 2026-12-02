#include "vkApplication.hpp"

#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <vector>

static const char* kValidationLayers[] { "VK_LAYER_KHRONOS_validation" };

static bool checkValidationLayerSupport()
{
	uint32_t layerCount;
	vkEnumerateInstanceLayerProperties(&layerCount, nullptr);

	std::vector<VkLayerProperties> availableLayers(layerCount);
	vkEnumerateInstanceLayerProperties(&layerCount, availableLayers.data());

	return std::any_of(availableLayers.begin(), availableLayers.end(), [](const VkLayerProperties& layer)
	{
		return layer.layerName == std::string_view{ kValidationLayers[0]};
	});
}

static void fillGlfwRequiredInstanceExtensions(VkInstanceCreateInfo& createInfo)
{
	uint32_t glfwExtensionCount = 0;
	const char** glfwExtensions;

	glfwExtensions = glfwGetRequiredInstanceExtensions(&glfwExtensionCount);
	createInfo.enabledExtensionCount = glfwExtensionCount;
	createInfo.ppEnabledExtensionNames = glfwExtensions;
}

static GLFWwindow* makeWindow()
{
	auto glfwStatus = glfwInit();
	assert(glfwStatus == GLFW_TRUE);
	
	glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
	glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);

	GLFWwindow* result = glfwCreateWindow(vkApplication::kWidth, vkApplication::kHeight, "Vulkan window", nullptr, nullptr);
	return result;
}

static VkInstance makeVulkanInstance()
{
	VkApplicationInfo appInfo{};
	appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
	appInfo.pApplicationName = "Hello Triangle";
	appInfo.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
	appInfo.pEngineName = "No Engine";
	appInfo.engineVersion = VK_MAKE_VERSION(1, 0, 0);
	appInfo.apiVersion = VK_API_VERSION_1_0;

	VkInstanceCreateInfo createInfo{};
	createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
	createInfo.pApplicationInfo = &appInfo;
	if constexpr (vkApplication::kDebugBuild)
	{
		if (checkValidationLayerSupport())
		{
			createInfo.enabledLayerCount = 1;
			createInfo.ppEnabledLayerNames = kValidationLayers;
		}
	}

	fillGlfwRequiredInstanceExtensions(createInfo);

	VkInstance vkInstance;
	VkResult vkResult = vkCreateInstance(&createInfo, nullptr, &vkInstance);
	assert(vkResult == VK_SUCCESS);
	
	return vkInstance;
}

static VkSurfaceKHR createSurface(VkInstance vkInstance, GLFWwindow* window)
{
	VkSurfaceKHR vkSurface;

	VkResult vkResult = glfwCreateWindowSurface(vkInstance, window, nullptr, &vkSurface);
	assert(vkResult == VK_SUCCESS);

	return vkSurface;
}

struct SwapChainSupportDetails
{
	VkSurfaceCapabilitiesKHR capabilities;
	std::vector<VkSurfaceFormatKHR> formats;
	std::vector<VkPresentModeKHR> presentModes;
};

SwapChainSupportDetails querySwapChainSupport(VkPhysicalDevice vkPhysDevice, VkSurfaceKHR vkSurface)
{
	VkResult vkResult;

	SwapChainSupportDetails details;
	vkResult = vkGetPhysicalDeviceSurfaceCapabilitiesKHR(vkPhysDevice, vkSurface, &details.capabilities);
	assert(vkResult == VK_SUCCESS);

	uint32_t formatCount;
	vkResult =vkGetPhysicalDeviceSurfaceFormatsKHR(vkPhysDevice, vkSurface, &formatCount, nullptr);
	assert(vkResult == VK_SUCCESS);

	assert(formatCount != 0);
	details.formats.resize(formatCount);
	vkGetPhysicalDeviceSurfaceFormatsKHR(vkPhysDevice, vkSurface, &formatCount, details.formats.data());

	uint32_t presentModeCount;
	vkGetPhysicalDeviceSurfacePresentModesKHR(vkPhysDevice, vkSurface, &presentModeCount, nullptr);

	assert(presentModeCount != 0);
	details.presentModes.resize(presentModeCount);
	vkGetPhysicalDeviceSurfacePresentModesKHR(vkPhysDevice, vkSurface, &presentModeCount, details.presentModes.data());

	return details;
}

VkSwapchainKHR makeSwapChain(VkPhysicalDevice vkPhysDevice, VkDevice vkDevice, VkSurfaceKHR vkSurface)
{
	SwapChainSupportDetails details = querySwapChainSupport(vkPhysDevice, vkSurface);

	auto it = std::find_if(details.formats.begin(), details.formats.end(), [](const VkSurfaceFormatKHR& format)
	{
		return format.colorSpace == VK_COLORSPACE_SRGB_NONLINEAR_KHR && format.format == VK_FORMAT_R8G8B8A8_UNORM;
	});

	if (it == details.formats.end())
		it = details.formats.begin();
	

	VkSwapchainCreateInfoKHR swapchainCreateInfo{};
	swapchainCreateInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
	swapchainCreateInfo.surface = vkSurface;
	swapchainCreateInfo.minImageCount = std::max(details.capabilities.minImageCount, std::min(details.capabilities.minImageCount + 1, details.capabilities.maxImageCount));
	swapchainCreateInfo.imageFormat = it->format;
	swapchainCreateInfo.imageColorSpace = it->colorSpace;
	swapchainCreateInfo.imageExtent = details.capabilities.currentExtent;
	swapchainCreateInfo.imageArrayLayers = 1;
	swapchainCreateInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
	swapchainCreateInfo.preTransform = details.capabilities.currentTransform;
	swapchainCreateInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
	swapchainCreateInfo.presentMode = details.presentModes.front();
	swapchainCreateInfo.clipped = VK_TRUE;
	swapchainCreateInfo.oldSwapchain = VK_NULL_HANDLE;

	VkSwapchainKHR vkSwapchain;
	VkResult vkResult = vkCreateSwapchainKHR(vkDevice, &swapchainCreateInfo, nullptr, &vkSwapchain);
	assert(vkResult == VK_SUCCESS);

	return vkSwapchain;
}

std::tuple<VkPhysicalDevice, VkDevice, VkQueue, VkQueue, VkSwapchainKHR> createDevice(VkInstance vkInstance, VkSurfaceKHR vkSurface)
{
	VkResult vkResult;

	uint32_t deviceCount = 0;
	vkResult = vkEnumeratePhysicalDevices(vkInstance, &deviceCount, nullptr);
	assert(vkResult == VK_SUCCESS);

	std::vector<VkPhysicalDevice> devices(deviceCount);
	vkResult = vkEnumeratePhysicalDevices(vkInstance, &deviceCount, devices.data());
	assert(vkResult == VK_SUCCESS);

	static const char* kRequiredDeviceExtensions[] =
	{
		VK_KHR_SWAPCHAIN_EXTENSION_NAME
	};

	auto physDeviceIt = std::find_if(devices.begin(), devices.end(), [](const VkPhysicalDevice& vkPhysDevice)
	{
		VkResult vkResult;

		uint32_t extensionCount;
		vkResult = vkEnumerateDeviceExtensionProperties(vkPhysDevice, nullptr, &extensionCount, nullptr);
		assert(vkResult == VK_SUCCESS);

		std::vector<VkExtensionProperties> availableExtensions(extensionCount);
		vkResult = vkEnumerateDeviceExtensionProperties(vkPhysDevice, nullptr, &extensionCount, availableExtensions.data());
		assert(vkResult == VK_SUCCESS);

		return std::all_of(std::begin(kRequiredDeviceExtensions), std::end(kRequiredDeviceExtensions), [&](const char* ext)
		{
			return std::any_of(availableExtensions.begin(), availableExtensions.end(), [&](const VkExtensionProperties& extension)
			{
				return std::string_view(ext) == std::string_view(extension.extensionName);
			});
		});
	});
	assert(physDeviceIt != devices.end());

	VkPhysicalDevice vkPhysDevice = *physDeviceIt;

	VkPhysicalDeviceProperties deviceProperties;
	vkGetPhysicalDeviceProperties(vkPhysDevice, &deviceProperties);
	std::cout << "Device name: \t" << deviceProperties.deviceName << '\n';

	uint32_t queueFamilyCount = 0;
	vkGetPhysicalDeviceQueueFamilyProperties(vkPhysDevice, &queueFamilyCount, nullptr);
	std::vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCount);
	vkGetPhysicalDeviceQueueFamilyProperties(vkPhysDevice, &queueFamilyCount, queueFamilies.data());

	auto graphicsQueueFamilyIt = std::find_if(queueFamilies.begin(), queueFamilies.end(), [](const VkQueueFamilyProperties& prop)
	{
		return (prop.queueFlags & VkQueueFlagBits::VK_QUEUE_GRAPHICS_BIT) != 0;
	});
	auto presentQueueFamilyIt = std::find_if(queueFamilies.begin(), queueFamilies.end(), [&](const VkQueueFamilyProperties& prop)
	{
		uint32_t index = static_cast<uint32_t>(&prop - queueFamilies.data());
		VkBool32 presentSupport = VK_FALSE;
		vkGetPhysicalDeviceSurfaceSupportKHR(vkPhysDevice, index, vkSurface, &presentSupport);

		return presentSupport == VK_TRUE;
	});
	assert(graphicsQueueFamilyIt != queueFamilies.end());
	assert(presentQueueFamilyIt != queueFamilies.end());

	static const float kQueuePriorities[] = { 1.0f };
	VkDeviceQueueCreateInfo queueCreateInfos[2] = {};
	for (VkDeviceQueueCreateInfo& queueCreateInfo : queueCreateInfos)
	{
		queueCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
		queueCreateInfo.queueCount = static_cast<uint32_t>(std::distance(std::begin(kQueuePriorities), std::end(kQueuePriorities)));
		queueCreateInfo.pQueuePriorities = kQueuePriorities;
	}

	if (graphicsQueueFamilyIt == presentQueueFamilyIt)
	{
		queueCreateInfos[0].queueFamilyIndex = queueCreateInfos[1].queueFamilyIndex = static_cast<uint32_t>(std::distance(queueFamilies.begin(), graphicsQueueFamilyIt));
	}
	else
	{
		queueCreateInfos[0].queueFamilyIndex = static_cast<uint32_t>(std::distance(queueFamilies.begin(), graphicsQueueFamilyIt));
		queueCreateInfos[1].queueFamilyIndex = static_cast<uint32_t>(std::distance(queueFamilies.begin(), presentQueueFamilyIt));
	}


	VkPhysicalDeviceFeatures deviceFeatures;
	vkGetPhysicalDeviceFeatures(vkPhysDevice, &deviceFeatures);

	VkDeviceCreateInfo createInfo{};
	createInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
	createInfo.queueCreateInfoCount = graphicsQueueFamilyIt == presentQueueFamilyIt ? 1 : 2;
	createInfo.pQueueCreateInfos = queueCreateInfos;
	createInfo.pEnabledFeatures = &deviceFeatures;
	createInfo.enabledExtensionCount = static_cast<uint32_t>(std::distance(std::begin(kRequiredDeviceExtensions), std::end(kRequiredDeviceExtensions)));
	createInfo.ppEnabledExtensionNames = kRequiredDeviceExtensions;

	VkDevice vkDevice;
	vkResult = vkCreateDevice(vkPhysDevice, &createInfo, nullptr, &vkDevice);
	assert(vkResult == VK_SUCCESS);

	VkQueue vkQueue;
	vkGetDeviceQueue(vkDevice, queueCreateInfos[0].queueFamilyIndex, 0, &vkQueue);
	VkQueue vkPresentQueue;
	vkGetDeviceQueue(vkDevice, queueCreateInfos[1].queueFamilyIndex, 0, &vkPresentQueue);

	VkSwapchainKHR vkSwapChain = makeSwapChain(vkPhysDevice, vkDevice, vkSurface);

	return std::make_tuple(vkPhysDevice, vkDevice, vkQueue, vkPresentQueue, vkSwapChain);
}

vkApplication::vkApplication()
{
	_window = makeWindow();
	_vkInstance = makeVulkanInstance();
	_vkSurface = createSurface(_vkInstance, _window);

	std::tie(_vkPhysDevice, _vkDevice, _vkQueue, _vkPresentQueue, _vkSwapchain) = createDevice(_vkInstance, _vkSurface);

	{
		VkResult vkResult;
		uint32_t imageCount;

		vkResult = vkGetSwapchainImagesKHR(_vkDevice, _vkSwapchain, &imageCount, nullptr);
		assert(vkResult == VK_SUCCESS);
		_vkSwapchainImages.resize(imageCount);
		
		vkResult = vkGetSwapchainImagesKHR(_vkDevice, _vkSwapchain, &imageCount, _vkSwapchainImages.data());
		assert(vkResult == VK_SUCCESS);
	}
}

vkApplication::~vkApplication()
{
	vkDestroySwapchainKHR(_vkDevice, _vkSwapchain, nullptr);
	vkDestroyDevice(_vkDevice, nullptr);
	vkDestroySurfaceKHR(_vkInstance, _vkSurface, nullptr);
	vkDestroyInstance(_vkInstance, nullptr);
	glfwDestroyWindow(_window);
	glfwTerminate();
}

void vkApplication::run()
{
	while (!glfwWindowShouldClose(_window))
	{
		glfwPollEvents();
	}
}
