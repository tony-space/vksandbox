#include "vkApplication.hpp"

#include <vulkan/vulkan.hpp>
#include <vulkan/vulkan_raii.hpp>
#include <GLFW/glfw3.h>

#include <algorithm>
#include <iterator>
#include <stdexcept>
#include <string_view>
#include <vector>

using glfw_window_ptr = std::unique_ptr<GLFWwindow, void(*)(GLFWwindow*)>;
static glfw_window_ptr make_window()
{
	glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
	glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);

	GLFWwindow* result = glfwCreateWindow(IApplication::kWidth, IApplication::kHeight, "Vulkan window", nullptr, nullptr);
	assert(result != nullptr);
	if (result == nullptr)
	{
		throw std::runtime_error("glfwCreateWindow failed");
	}

	if constexpr (IApplication::kDebugBuild)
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

static vk::raii::SurfaceKHR create_surface(const vk::raii::Instance& vkInstance, const glfw_window_ptr& glfwWindow)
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

static const std::vector<vk::LayerProperties>& instance_layer_properties()
{
	static std::vector<vk::LayerProperties> props = vk::enumerateInstanceLayerProperties();
	return props;
}

static void fill_glfw_required_instance_extensions(vk::InstanceCreateInfo& createInfo)
{
	uint32_t glfwExtensionCount = 0;
	const char** glfwExtensions;

	glfwExtensions = glfwGetRequiredInstanceExtensions(&glfwExtensionCount);
	createInfo.enabledExtensionCount = glfwExtensionCount;
	createInfo.ppEnabledExtensionNames = glfwExtensions;
}

static void fill_validation_layers(vk::InstanceCreateInfo& createInfo)
{
	if constexpr (IApplication::kDebugBuild)
	{
		static const char* kValidationLayers[]{ "VK_LAYER_KHRONOS_validation" };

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

static vk::raii::PhysicalDevice select_physical_device(const vk::raii::Instance& vkInstance)
{
	static const char* kRequiredDeviceExtensions[] =
	{
		VK_KHR_SWAPCHAIN_EXTENSION_NAME
	};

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

	if (deviceIt == physicalDevices.end())
	{
		throw std::runtime_error("Device not found");
	}

	return *deviceIt;
}

static auto make_device(const vk::raii::PhysicalDevice& vkPhysDevice, const vk::raii::SurfaceKHR& vkSurface)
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
		vkDevice = vk::raii::Device(vkPhysDevice, deviceCreateInfo);
	}
	else
	{
		vk::DeviceQueueCreateInfo deviceQueueCreateInfo({}, graphicsQueueIdx, 1, kQueuePriorities);
		vk::DeviceCreateInfo deviceCreateInfo = vk::DeviceCreateInfo({}, deviceQueueCreateInfo);
		vkDevice = vk::raii::Device(vkPhysDevice, deviceCreateInfo);
	}

	vk::raii::Queue vkQueue(vkDevice.getQueue(graphicsQueueIdx, 0));
	vk::raii::Queue vkPresentQueue(vkDevice.getQueue(presentQueueIdx, 0));

	return std::make_tuple(std::move(vkDevice), std::move(vkQueue), std::move(vkPresentQueue));
}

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
		_surface = create_surface(_vkInstance, _glfwWindow);

		_vkPhysDevice = select_physical_device(_vkInstance);
		std::tie(_vkDevice, _vkQueue, _vkPresentQueue) = make_device(_vkPhysDevice, _surface);
	}
	void run() override
	{
		while (!glfwWindowShouldClose(_glfwWindow.get()))
		{
			glfwPollEvents();
		}
	}
private:
	vk::raii::Instance _vkInstance{ nullptr };
	glfw_window_ptr _glfwWindow{ nullptr, nullptr };
	vk::raii::SurfaceKHR _surface{ nullptr };
	vk::raii::PhysicalDevice _vkPhysDevice{ nullptr };
	vk::raii::Device _vkDevice{ nullptr };
	vk::raii::Queue _vkQueue{ nullptr };
	vk::raii::Queue _vkPresentQueue{ nullptr };
};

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
