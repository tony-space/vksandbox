#pragma once

//#define GLFW_INCLUDE_VULKAN
#include <vulkan/vulkan.hpp>
#include <GLFW/glfw3.h>

#include <vector>

class vkApplication
{
public:
#ifdef NDEBUG
	static constexpr bool kDebugBuild = false;
#else
	static constexpr bool kDebugBuild = true;
#endif // NDEBUG
	static constexpr int kWidth = 1280;
	static constexpr int kHeight = 800;


	vkApplication();
	~vkApplication();
	
	void run();
private:
	GLFWwindow* _window;
	
	VkInstance _vkInstance;
	VkSurfaceKHR _vkSurface;
	VkSwapchainKHR _vkSwapchain;
	std::vector<VkImage> _vkSwapchainImages;
	
	VkPhysicalDevice _vkPhysDevice;
	VkDevice _vkDevice;
	
	VkQueue _vkQueue;
	VkQueue _vkPresentQueue;
};
