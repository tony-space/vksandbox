#include "vkApplication.hpp"

#include <vulkan/vulkan_raii.hpp>
#include <GLFW/glfw3.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string_view>
#include <vector>

#ifdef NDEBUG
static constexpr bool kDebugBuild = false;
#else
static constexpr bool kDebugBuild = true;
#endif // NDEBUG

// static constexpr bool kQueueFamilyForwardSeach = true;

static constexpr int kWidth = 1280;
static constexpr int kHeight = 800;

static const char* kValidationLayers[]
{
	"VK_LAYER_KHRONOS_validation"
};

static const char* kRequiredDeviceExtensions[]
{
	VK_KHR_SWAPCHAIN_EXTENSION_NAME
};

static std::vector<char> fetch_binary(const std::filesystem::path& path)
{
	std::ifstream stream(path, std::ios_base::binary);
	assert(!stream.fail());
	if (stream.fail())
	{
		throw std::system_error(std::make_error_code(std::errc::no_such_file_or_directory));
	}

	return { std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>() };
}

class VkApplication : public IApplication
{
public:
	VkApplication(const std::filesystem::path& shadersDir)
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

		_swapchainInfo = make_swapchain(_vkPhysDevice, _vkSurface, _deviceQueueInfo);
		create_graphics_pipeline(_deviceQueueInfo.vkDevice, shadersDir);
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

	struct SwapchainInfo
	{
		vk::Extent2D extent;
		vk::Format format;
		vk::raii::SwapchainKHR vkSwapchain{ nullptr };
		std::vector<vk::Image> vkSwapchainImages;
		std::vector<vk::raii::ImageView> vkImageViews;
	};

	vk::raii::Instance _vkInstance{ nullptr };
	glfw_window_ptr _glfwWindow{ nullptr, nullptr };
	vk::raii::SurfaceKHR _vkSurface{ nullptr };
	vk::raii::PhysicalDevice _vkPhysDevice{ nullptr };
	DeviceQueueInfo _deviceQueueInfo;
	SwapchainInfo _swapchainInfo;

	static glfw_window_ptr make_window();
	static vk::raii::SurfaceKHR create_surface(const vk::raii::Instance& vkInstance, const glfw_window_ptr& glfwWindow);
	static const std::vector<vk::LayerProperties>& instance_layer_properties();
	static void fill_glfw_required_instance_extensions(vk::InstanceCreateInfo& createInfo);
	static void fill_validation_layers(vk::InstanceCreateInfo& createInfo);
	static vk::raii::PhysicalDevice select_physical_device(const vk::raii::Instance& vkInstance);
	static DeviceQueueInfo make_device(const vk::raii::PhysicalDevice& vkPhysDevice, const vk::raii::SurfaceKHR& vkSurface);
	static SwapchainInfo make_swapchain(const vk::raii::PhysicalDevice& vkPhysDevice, const vk::raii::SurfaceKHR& vkSurface, const DeviceQueueInfo& deviceQueueInfo);
	static void create_graphics_pipeline(const vk::raii::Device& device, const std::filesystem::path& shadersDir);
	static vk::raii::ShaderModule create_shader_module(const vk::raii::Device& device, const std::vector<char>& bin);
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
	vk::DeviceQueueCreateInfo deviceQueueCreateInfos[2] =
	{
		{{}, graphicsQueueIdx, 1, kQueuePriorities},
		{{}, presentQueueIdx, 1, kQueuePriorities}
	};
	vk::DeviceCreateInfo deviceCreateInfo = vk::DeviceCreateInfo();
	deviceCreateInfo.setPEnabledExtensionNames(kRequiredDeviceExtensions);
	deviceCreateInfo.setPQueueCreateInfos(deviceQueueCreateInfos);
	deviceCreateInfo.setQueueCreateInfoCount(graphicsQueueIdx != presentQueueIdx ? 2 : 1);
	vk::raii::Device vkDevice = vk::raii::Device(vkPhysDevice, deviceCreateInfo);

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

VkApplication::SwapchainInfo VkApplication::make_swapchain(const vk::raii::PhysicalDevice& vkPhysDevice, const vk::raii::SurfaceKHR& vkSurface, const DeviceQueueInfo& deviceQueueInfo)
{
	vk::SurfaceCapabilitiesKHR surfaceCapabilities = vkPhysDevice.getSurfaceCapabilitiesKHR(vkSurface);
	std::vector<vk::SurfaceFormatKHR> surfaceFormats = vkPhysDevice.getSurfaceFormatsKHR(vkSurface);
	std::vector<vk::PresentModeKHR> presentModes = vkPhysDevice.getSurfacePresentModesKHR(vkSurface);

	static constexpr vk::Format kPreferredFormats[]
	{
		vk::Format::eR8G8B8A8Unorm,
		vk::Format::eB8G8R8A8Unorm
	};

	std::vector<vk::SurfaceFormatKHR>::const_iterator surfaceFormatIt = surfaceFormats.begin();
	for (const auto& preferredFormat : kPreferredFormats)
	{
		auto it = std::ranges::find_if(surfaceFormats, [&](const vk::SurfaceFormatKHR& surfaceFormat)
		{
			return vk::ColorSpaceKHR::eSrgbNonlinear == surfaceFormat.colorSpace && preferredFormat == surfaceFormat.format;
		});

		if (it != surfaceFormats.end())
		{
			surfaceFormatIt = it;
			break;
		}
	}

	vk::Extent2D swapchainExtent = surfaceCapabilities.currentExtent;
	if (swapchainExtent.width == (std::numeric_limits<uint32_t>::max)())
	{
		swapchainExtent.width = std::max(surfaceCapabilities.minImageExtent.width, std::min(surfaceCapabilities.maxImageExtent.width, static_cast<uint32_t>(kWidth)));
	}
	if (swapchainExtent.height == (std::numeric_limits<uint32_t>::max)())
	{
		swapchainExtent.height = std::max(surfaceCapabilities.minImageExtent.height, std::min(surfaceCapabilities.maxImageExtent.height, static_cast<uint32_t>(kHeight)));
	}

	uint32_t queueIndices[] = { deviceQueueInfo.graphicsQueueIndex, deviceQueueInfo.presentQueueIndex };
	vk::SwapchainCreateInfoKHR swapchainCreateInfo({},
		vkSurface,
		std::max(surfaceCapabilities.minImageCount, std::min(surfaceCapabilities.minImageCount + 1, surfaceCapabilities.maxImageCount)),
		surfaceFormatIt->format,
		surfaceFormatIt->colorSpace,
		swapchainExtent,
		1,
		vk::ImageUsageFlagBits::eColorAttachment,
		vk::SharingMode::eConcurrent,
		queueIndices,
		surfaceCapabilities.currentTransform,
		vk::CompositeAlphaFlagBitsKHR::eOpaque,
		presentModes.front(),
		VK_TRUE
	);

	if (deviceQueueInfo.graphicsQueueIndex == deviceQueueInfo.presentQueueIndex)
	{
		swapchainCreateInfo.setImageSharingMode(vk::SharingMode::eExclusive);
		swapchainCreateInfo.setQueueFamilyIndexCount(1);
	}

	vk::raii::SwapchainKHR vkSwapchain = deviceQueueInfo.vkDevice.createSwapchainKHR(swapchainCreateInfo);
	std::vector<vk::Image> swapchainImages = vkSwapchain.getImages();

	std::vector<vk::raii::ImageView> imageViews;
	imageViews.reserve(swapchainImages.size());
	std::transform(swapchainImages.begin(), swapchainImages.end(), std::back_inserter(imageViews), [&](const vk::Image& swapchainImage)
	{
		vk::ImageViewCreateInfo info({},
			swapchainImage,
			vk::ImageViewType::e2D,
			surfaceFormatIt->format,
			{},
			vk::ImageSubresourceRange(
			vk::ImageAspectFlagBits::eColor,
			0, 1, 0, 1)
		);

		return deviceQueueInfo.vkDevice.createImageView(info);
	});

	return SwapchainInfo
	{
		.extent = swapchainExtent,
		.format = surfaceFormatIt->format,
		.vkSwapchain = std::move(vkSwapchain),
		.vkSwapchainImages = std::move(swapchainImages),
		.vkImageViews = std::move(imageViews)
	};
}

void VkApplication::create_graphics_pipeline(const vk::raii::Device& device, const std::filesystem::path& shadersDir)
{
	vk::raii::ShaderModule vert = create_shader_module(device, fetch_binary(shadersDir / "blit1.vert.spv"));
	vk::raii::ShaderModule frag = create_shader_module(device, fetch_binary(shadersDir / "blit1.frag.spv"));
}

vk::raii::ShaderModule VkApplication::create_shader_module(const vk::raii::Device& device, const std::vector<char>& bin)
{
	vk::ShaderModuleCreateInfo info;
	info.codeSize = bin.size();
	info.pCode = reinterpret_cast<const uint32_t*>(bin.data());

	return { device, info };
}

std::unique_ptr<IApplication, void (*)(IApplication*)> IApplication::make(const std::filesystem::path& shadersDir)
{
	auto glfwStatus = glfwInit();
	assert(glfwStatus == GLFW_TRUE);

	try
	{
		//return std::make_unique<VkApplication>();
		return std::unique_ptr<IApplication, void (*)(IApplication*)>(new VkApplication(shadersDir), +[](IApplication* app)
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
