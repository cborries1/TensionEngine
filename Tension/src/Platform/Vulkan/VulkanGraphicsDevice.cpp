#include "Platform/Vulkan/VulkanGraphicsDevice.h"

#define VULKAN_HPP_DISPATCH_LOADER_DYNAMIC 1
#include <vulkan/vulkan.hpp>
VULKAN_HPP_DEFAULT_DISPATCH_LOADER_DYNAMIC_STORAGE

#include "Tension/Core/Log.h"

#include <cstdint>
#include <cstring>
#include <exception>
#include <vector>

namespace Tension
{

	namespace
	{

		const char* VulkanResult(VkResult result)
		{
			switch (result)
			{
				case VK_SUCCESS:
					return "success";
				case VK_ERROR_OUT_OF_HOST_MEMORY:
					return "out of host memory";
				case VK_ERROR_OUT_OF_DEVICE_MEMORY:
					return "out of device memory";
				case VK_ERROR_INITIALIZATION_FAILED:
					return "initialization failed";
				case VK_ERROR_INCOMPATIBLE_DRIVER:
					return "incompatible driver";
				default:
					return "vulkan error";
			}
		}

		void DestroyVulkan(VkInstance instance, VkDevice device)
		{
			if (device != VK_NULL_HANDLE)
				vkDestroyDevice(device, nullptr);
			if (instance != VK_NULL_HANDLE)
				vkDestroyInstance(instance, nullptr);
		}

	} // namespace

	void DeviceMessages::message(nvrhi::MessageSeverity severity, const char* messageText)
	{
		const char* text =
			messageText != nullptr && messageText[0] != '\0' ? messageText : "Vulkan device reported an error";
		if (!m_Text.empty())
			m_Text += '\n';
		m_Text += text;
		if (severity == nvrhi::MessageSeverity::Error || severity == nvrhi::MessageSeverity::Fatal)
		{
			m_Error = true;
			TN_CORE_ERROR("{}", text);
		}
		else if (severity == nvrhi::MessageSeverity::Warning)
			TN_CORE_WARN("{}", text);
	}

	void DeviceMessages::Clear()
	{
		m_Error = false;
		m_Text.clear();
	}

	GraphicsApi VulkanGraphicsDevice::GetApi() const
	{
		return GraphicsApi::Vulkan;
	}

	bool VulkanGraphicsDevice::IsAcquired() const
	{
		return m_Device != nullptr;
	}

	std::string_view VulkanGraphicsDevice::AcquireError() const
	{
		return m_AcquireError;
	}

	bool VulkanGraphicsDevice::TryAcquire()
	{
		if (m_Device != nullptr)
			return true;

		m_AcquireError.clear();
		m_Messages.Clear();

		VkApplicationInfo application{};
		application.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
		application.pApplicationName = "Tension";
		application.apiVersion = VK_API_VERSION_1_2;

		VkInstanceCreateInfo instanceInfo{};
		instanceInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
		instanceInfo.pApplicationInfo = &application;

		VkInstance instance = VK_NULL_HANDLE;
		VkResult result = vkCreateInstance(&instanceInfo, nullptr, &instance);
		if (result != VK_SUCCESS)
		{
			m_AcquireError = std::string("Vulkan instance creation failed: ") + VulkanResult(result);
			return false;
		}

		std::uint32_t deviceCount = 0;
		result = vkEnumeratePhysicalDevices(instance, &deviceCount, nullptr);
		if (result != VK_SUCCESS || deviceCount == 0)
		{
			DestroyVulkan(instance, VK_NULL_HANDLE);
			m_AcquireError = "No Vulkan physical device is available";
			return false;
		}

		std::vector<VkPhysicalDevice> devices(deviceCount);
		vkEnumeratePhysicalDevices(instance, &deviceCount, devices.data());

		VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
		std::uint32_t graphicsFamily = 0;
		for (VkPhysicalDevice candidate : devices)
		{
			std::uint32_t familyCount = 0;
			vkGetPhysicalDeviceQueueFamilyProperties(candidate, &familyCount, nullptr);
			std::vector<VkQueueFamilyProperties> families(familyCount);
			vkGetPhysicalDeviceQueueFamilyProperties(candidate, &familyCount, families.data());
			for (std::uint32_t family = 0; family < familyCount; ++family)
			{
				if ((families[family].queueFlags & VK_QUEUE_GRAPHICS_BIT) != 0)
				{
					physicalDevice = candidate;
					graphicsFamily = family;
					break;
				}
			}

			if (physicalDevice != VK_NULL_HANDLE)
				break;
		}

		if (physicalDevice == VK_NULL_HANDLE)
		{
			DestroyVulkan(instance, VK_NULL_HANDLE);
			m_AcquireError = "No Vulkan graphics queue is available";
			return false;
		}

		const float priority = 1.0f;
		VkDeviceQueueCreateInfo queueInfo{};
		queueInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
		queueInfo.queueFamilyIndex = graphicsFamily;
		queueInfo.queueCount = 1;
		queueInfo.pQueuePriorities = &priority;

		VkPhysicalDeviceVulkan12Features features12{};
		features12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
		features12.timelineSemaphore = VK_TRUE;
		features12.descriptorIndexing = VK_TRUE;
		features12.runtimeDescriptorArray = VK_TRUE;
		features12.descriptorBindingPartiallyBound = VK_TRUE;
		features12.descriptorBindingVariableDescriptorCount = VK_TRUE;
		features12.shaderSampledImageArrayNonUniformIndexing = VK_TRUE;
		features12.bufferDeviceAddress = VK_TRUE;

		VkPhysicalDeviceFeatures2 features2{};
		features2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
		features2.pNext = &features12;
		features2.features.samplerAnisotropy = VK_TRUE;
		features2.features.fragmentStoresAndAtomics = VK_TRUE;

		VkDeviceCreateInfo deviceInfo{};
		deviceInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
		deviceInfo.pNext = &features2;
		deviceInfo.queueCreateInfoCount = 1;
		deviceInfo.pQueueCreateInfos = &queueInfo;

		VkDevice device = VK_NULL_HANDLE;
		result = vkCreateDevice(physicalDevice, &deviceInfo, nullptr, &device);
		if (result != VK_SUCCESS)
		{
			DestroyVulkan(instance, VK_NULL_HANDLE);
			m_AcquireError = std::string("Vulkan device creation failed: ") + VulkanResult(result);
			return false;
		}

		VkQueue queue = VK_NULL_HANDLE;
		vkGetDeviceQueue(device, graphicsFamily, 0, &queue);

		nvrhi::vulkan::DeviceDesc description;
		description.instance = instance;
		description.physicalDevice = physicalDevice;
		description.device = device;
		description.graphicsQueue = queue;
		description.graphicsQueueIndex = static_cast<int>(graphicsFamily);
		description.computeQueue = queue;
		description.computeQueueIndex = static_cast<int>(graphicsFamily);
		description.transferQueue = queue;
		description.transferQueueIndex = static_cast<int>(graphicsFamily);
		description.bufferDeviceAddressSupported = true;
		description.errorCB = &m_Messages;
		VULKAN_HPP_DEFAULT_DISPATCHER.init(instance, vkGetInstanceProcAddr, device);

		nvrhi::vulkan::DeviceHandle nvrhiDevice;
		try
		{
			nvrhiDevice = nvrhi::vulkan::createDevice(description);
		}
		catch (const std::exception& exception)
		{
			DestroyVulkan(instance, device);
			m_AcquireError = exception.what();
			return false;
		}
		catch (...)
		{
			DestroyVulkan(instance, device);
			m_AcquireError = "NVRHI device creation failed";
			return false;
		}

		if (nvrhiDevice == nullptr || m_Messages.HasError())
		{
			nvrhiDevice = nullptr;
			DestroyVulkan(instance, device);
			m_AcquireError = m_Messages.Text().empty() ? "NVRHI device creation failed" : m_Messages.Text();
			return false;
		}

		m_Instance = instance;
		m_VulkanDevice = device;
		m_Device = nvrhiDevice;
		return true;
	}

	bool VulkanGraphicsDevice::ReadPresentedImage(std::uint8_t* rgba, std::uint32_t width, std::uint32_t height,
												  std::string& error)
	{
		const std::size_t byteCount = static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4;
		if (rgba == nullptr || width == 0 || height == 0)
		{
			error = "Presented image size is empty";
			return false;
		}
		if (m_PresentedWidth != width || m_PresentedHeight != height || m_Presented.size() != byteCount)
		{
			error = m_ReadbackError.empty() ? "Presented image is not available" : m_ReadbackError;
			return false;
		}

		std::memcpy(rgba, m_Presented.data(), byteCount);
		error.clear();
		return true;
	}

	bool VulkanGraphicsDevice::CompilePbrShaders(std::string& error)
	{
		if (m_ShadersCompiled)
		{
			error = m_Shaders.FirstError();
			return error.empty();
		}

		m_Shaders = CompilePbrShaderBinaries();
		m_ShadersCompiled = true;
		error = m_Shaders.FirstError();
		return error.empty();
	}

	std::unique_ptr<GraphicsDevice> GraphicsDevice::Create(GraphicsApi api)
	{
		switch (api)
		{
			case GraphicsApi::Vulkan:
				return std::make_unique<VulkanGraphicsDevice>();
		}

		return nullptr;
	}

} // namespace Tension
