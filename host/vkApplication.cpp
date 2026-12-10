#include "vkApplication.hpp"

#include <vulkan/vulkan.hpp>
#include <vulkan/vulkan_raii.hpp>
#include <GLFW/glfw3.h>

#include <algorithm>
#include <iterator>
#include <stdexcept>
#include <string_view>
#include <vector>

static const char* kValidationLayers[]{ "VK_LAYER_KHRONOS_validation" };

static const char* kRequiredDeviceExtensions[] =
{
	VK_KHR_SWAPCHAIN_EXTENSION_NAME
};

class VkApplication : public IApplication
{
public:
	VkApplication()
	{
		vk::ApplicationInfo applicationInfo("VkSandbox", VK_MAKE_VERSION(1, 0, 0), "No Engine", VK_MAKE_VERSION(1, 0, 0), VK_API_VERSION_1_1);
		vk::InstanceCreateInfo instanceCreateInfo({}, &applicationInfo);
		fill_glfw_required_instance_extensions(instanceCreateInfo);
		fill_validation_layers(instanceCreateInfo);

		vk::raii::Context context;
		_vkInstance = vk::raii::Instance(context, instanceCreateInfo);

		_glfwWindow = make_window();
		_vkSurface = create_surface(_vkInstance, _glfwWindow);

		_vkPhysDevice = select_physical_device(_vkInstance);
		_deviceQueueInfo = make_device(_vkPhysDevice, _vkSurface);

		_vkSwapchain = make_swapchain(_vkPhysDevice, _vkSurface, _deviceQueueInfo);
	}
	void run() override
	{
		while (!glfwWindowShouldClose(_glfwWindow.get()))
		{
			glfwPollEvents();
		}
	}
private:
	using glfw_window_ptr = std::unique_ptr<GLFWwindow, void(*)(GLFWwindow*)>;

	struct DeviceQueueInfo
	{
		vk::raii::Device vkDevice{ nullptr };
		vk::raii::Queue vkGraphicsQueue{ nullptr };
		vk::raii::Queue vkPresentQueue{ nullptr };
		uint32_t graphicsQueueIndex{ 0 };
		uint32_t presentQueueIndex{ 0 };
	};

	vk::raii::Instance _vkInstance{ nullptr };
	glfw_window_ptr _glfwWindow{ nullptr, nullptr };
	vk::raii::SurfaceKHR _vkSurface{ nullptr };
	vk::raii::PhysicalDevice _vkPhysDevice{ nullptr };
	DeviceQueueInfo _deviceQueueInfo;
	vk::raii::SwapchainKHR _vkSwapchain{ nullptr };

	static glfw_window_ptr make_window();
	static vk::raii::SurfaceKHR create_surface(const vk::raii::Instance& vkInstance, const glfw_window_ptr& glfwWindow);
	static const std::vector<vk::LayerProperties>& instance_layer_properties();
	static void fill_glfw_required_instance_extensions(vk::InstanceCreateInfo& createInfo);
	static void fill_validation_layers(vk::InstanceCreateInfo& createInfo);
	static vk::raii::PhysicalDevice select_physical_device(const vk::raii::Instance& vkInstance);
	static DeviceQueueInfo make_device(const vk::raii::PhysicalDevice& vkPhysDevice, const vk::raii::SurfaceKHR& vkSurface);
	static vk::raii::SwapchainKHR make_swapchain(const vk::raii::PhysicalDevice& vkPhysDevice, const vk::raii::SurfaceKHR& vkSurface, const DeviceQueueInfo& deviceQueueInfo);
};


VkApplication::glfw_window_ptr VkApplication::make_window()
{
	glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
	glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);

	GLFWwindow* result = glfwCreateWindow(kWidth, kHeight, "Vulkan window", nullptr, nullptr);
	assert(result != nullptr);
	if (result == nullptr)
	{
		throw std::runtime_error("glfwCreateWindow failed");
	}

	if constexpr (kDebugBuild)
	{
		return std::unique_ptr<GLFWwindow, void(*)(GLFWwindow*)>(result, +[](GLFWwindow* ptr)
		{
			glfwDestroyWindow(ptr);
		});
	}
	else
	{
		return std::unique_ptr<GLFWwindow, void(*)(GLFWwindow*)>(result, glfwDestroyWindow);
	}
}

vk::raii::SurfaceKHR VkApplication::create_surface(const vk::raii::Instance& vkInstance, const glfw_window_ptr& glfwWindow)
{
	VkSurfaceKHR vkSurface;

	VkResult vkResult = glfwCreateWindowSurface(*vkInstance, glfwWindow.get(), nullptr, &vkSurface);
	assert(vkResult == VK_SUCCESS);
	if (vkResult != VK_SUCCESS)
	{
		throw std::runtime_error("glfwCreateWindowSurface failed");
	}

	return vk::raii::SurfaceKHR(vkInstance, vkSurface);
}

const std::vector<vk::LayerProperties>& VkApplication::instance_layer_properties()
{
	static std::vector<vk::LayerProperties> props = vk::enumerateInstanceLayerProperties();
	return props;
}

void VkApplication::fill_glfw_required_instance_extensions(vk::InstanceCreateInfo& createInfo)
{
	uint32_t glfwExtensionCount = 0;
	const char** glfwExtensions;

	glfwExtensions = glfwGetRequiredInstanceExtensions(&glfwExtensionCount);
	createInfo.enabledExtensionCount = glfwExtensionCount;
	createInfo.ppEnabledExtensionNames = glfwExtensions;
}

void VkApplication::fill_validation_layers(vk::InstanceCreateInfo& createInfo)
{
	if constexpr (kDebugBuild)
	{
		const auto& layerProperties = instance_layer_properties();

		auto allLayersPresent = std::ranges::all_of(kValidationLayers, [&](std::string_view layer)
		{
			auto it = std::ranges::find_if(layerProperties, [&](const vk::LayerProperties& prop)
			{
				return prop.layerName == layer;
			});

			return it != layerProperties.end();
		});

		if (allLayersPresent)
		{
			createInfo.enabledLayerCount = static_cast<uint32_t>(std::size(kValidationLayers));
			createInfo.ppEnabledLayerNames = kValidationLayers;
		}
	}
}

vk::raii::PhysicalDevice VkApplication::select_physical_device(const vk::raii::Instance& vkInstance)
{
	vk::raii::PhysicalDevices physicalDevices(vkInstance);

	auto deviceIt = std::ranges::find_if(physicalDevices, [&](const vk::raii::PhysicalDevice& physDev)
	{
		std::vector<vk::ExtensionProperties> extProps = physDev.enumerateDeviceExtensionProperties();
		return std::ranges::all_of(kRequiredDeviceExtensions, [&](std::string_view requiredExt)
		{
			return std::ranges::any_of(extProps, [&](const vk::ExtensionProperties& devExt)
			{
				return devExt.extensionName == requiredExt;
			});
		});
	});

	assert(deviceIt != physicalDevices.end());
	if (deviceIt == physicalDevices.end())
	{
		throw std::runtime_error("Device not found");
	}

	return *deviceIt;
}

VkApplication::DeviceQueueInfo VkApplication::make_device(const vk::raii::PhysicalDevice& vkPhysDevice, const vk::raii::SurfaceKHR& vkSurface)
{
	std::vector<vk::QueueFamilyProperties> queueFamilies = vkPhysDevice.getQueueFamilyProperties();

	auto graphicsQueueFamilyIt = std::ranges::find_if(queueFamilies, [](const vk::QueueFamilyProperties& props)
	{
		return static_cast<bool>(props.queueFlags & vk::QueueFlagBits::eGraphics);
	});

	auto presentQueueFamilyIt = std::ranges::find_if(queueFamilies, [&](const vk::QueueFamilyProperties& props)
	{
		return VK_TRUE == vkPhysDevice.getSurfaceSupportKHR(static_cast<uint32_t>(&props - queueFamilies.data()), vkSurface);
	});

	assert(graphicsQueueFamilyIt != queueFamilies.end());
	assert(presentQueueFamilyIt != queueFamilies.end());
	if (graphicsQueueFamilyIt == queueFamilies.end())
	{
		throw std::runtime_error("cannot find graphics queue family");
	}
	if (presentQueueFamilyIt == queueFamilies.end())
	{
		throw std::runtime_error("cannot find presentation queue family");
	}

	uint32_t graphicsQueueIdx = static_cast<uint32_t>(std::distance(queueFamilies.begin(), graphicsQueueFamilyIt));
	uint32_t presentQueueIdx = static_cast<uint32_t>(std::distance(queueFamilies.begin(), presentQueueFamilyIt));

	static const float kQueuePriorities[] = { 1.0f };

	vk::raii::Device vkDevice(nullptr);
	if (graphicsQueueIdx != presentQueueIdx)
	{
		vk::DeviceQueueCreateInfo deviceQueueCreateInfo[2] =
		{
			{{}, graphicsQueueIdx, 1, kQueuePriorities},
			{{}, presentQueueIdx, 1, kQueuePriorities}
		};

		vk::DeviceCreateInfo deviceCreateInfo = vk::DeviceCreateInfo({}, deviceQueueCreateInfo);
		deviceCreateInfo.setPEnabledExtensionNames(kRequiredDeviceExtensions);
		vkDevice = vk::raii::Device(vkPhysDevice, deviceCreateInfo);
	}
	else
	{
		vk::DeviceQueueCreateInfo deviceQueueCreateInfo({}, graphicsQueueIdx, 1, kQueuePriorities);
		vk::DeviceCreateInfo deviceCreateInfo = vk::DeviceCreateInfo({}, deviceQueueCreateInfo);
		deviceCreateInfo.setPEnabledExtensionNames(kRequiredDeviceExtensions);
		vkDevice = vk::raii::Device(vkPhysDevice, deviceCreateInfo);
	}

	vk::raii::Queue vkGraphicsQueue(vkDevice.getQueue(graphicsQueueIdx, 0));
	vk::raii::Queue vkPresentQueue(vkDevice.getQueue(presentQueueIdx, 0));

	return
	{
		.vkDevice = std::move(vkDevice),
		.vkGraphicsQueue = std::move(vkGraphicsQueue),
		.vkPresentQueue = std::move(vkPresentQueue),
		.graphicsQueueIndex = graphicsQueueIdx,
		.presentQueueIndex = presentQueueIdx
	};
}

vk::raii::SwapchainKHR VkApplication::make_swapchain(const vk::raii::PhysicalDevice& vkPhysDevice, const vk::raii::SurfaceKHR& vkSurface, const DeviceQueueInfo& deviceQueueInfo)
{
	vk::SurfaceCapabilitiesKHR surfaceCapabilites = vkPhysDevice.getSurfaceCapabilitiesKHR(vkSurface);
	std::vector<vk::SurfaceFormatKHR> surfaceFormats = vkPhysDevice.getSurfaceFormatsKHR(vkSurface);
	std::vector<vk::PresentModeKHR> presentModes = vkPhysDevice.getSurfacePresentModesKHR(vkSurface);

	auto surfaceFormatIt = std::ranges::find_if(surfaceFormats, [](const vk::SurfaceFormatKHR& surfaceFormat)
	{
		return vk::ColorSpaceKHR::eSrgbNonlinear == surfaceFormat.colorSpace && vk::Format::eR8G8B8A8Unorm == surfaceFormat.format;
	});
	assert(surfaceFormatIt != surfaceFormats.end());
	if (surfaceFormatIt == surfaceFormats.end())
	{
		throw std::runtime_error("can't find surface format");
	}

	vk::raii::SwapchainKHR vkSwapchain{ nullptr };
	if (deviceQueueInfo.graphicsQueueIndex != deviceQueueInfo.presentQueueIndex)
	{
		uint32_t queueIndices[] = { deviceQueueInfo.graphicsQueueIndex, deviceQueueInfo.presentQueueIndex };
		vk::SwapchainCreateInfoKHR swapchainCreateInfo({},
			vkSurface,
			std::max(surfaceCapabilites.minImageCount, std::min(surfaceCapabilites.minImageCount + 1, surfaceCapabilites.maxImageCount)),
			surfaceFormatIt->format,
			surfaceFormatIt->colorSpace,
			surfaceCapabilites.currentExtent,
			1,
			vk::ImageUsageFlagBits::eColorAttachment,
			vk::SharingMode::eConcurrent,
			queueIndices,
			surfaceCapabilites.currentTransform,
			vk::CompositeAlphaFlagBitsKHR::eOpaque,
			presentModes.front(),
			VK_TRUE
		);

		vkSwapchain = deviceQueueInfo.vkDevice.createSwapchainKHR(swapchainCreateInfo);
	}
	else
	{
		vk::SwapchainCreateInfoKHR swapchainCreateInfo({},
			vkSurface,
			std::max(surfaceCapabilites.minImageCount, std::min(surfaceCapabilites.minImageCount + 1, surfaceCapabilites.maxImageCount)),
			surfaceFormatIt->format,
			surfaceFormatIt->colorSpace,
			surfaceCapabilites.currentExtent,
			1,
			vk::ImageUsageFlagBits::eColorAttachment,
			vk::SharingMode::eExclusive,
			deviceQueueInfo.graphicsQueueIndex,
			surfaceCapabilites.currentTransform,
			vk::CompositeAlphaFlagBitsKHR::eOpaque,
			presentModes.front(),
			VK_TRUE
		);

		vkSwapchain = deviceQueueInfo.vkDevice.createSwapchainKHR(swapchainCreateInfo);
	}

	return vkSwapchain;
}

std::unique_ptr<IApplication, void (*)(IApplication*)> IApplication::make()
{
	auto glfwStatus = glfwInit();
	assert(glfwStatus == GLFW_TRUE);

	try
	{
		//return std::make_unique<VkApplication>();
		return std::unique_ptr<IApplication, void (*)(IApplication*)>(new VkApplication(), +[](IApplication* app)
		{
			delete app;
			glfwTerminate();
		});
	}
	catch (...)
	{
		glfwTerminate();
		throw;
	}
}
