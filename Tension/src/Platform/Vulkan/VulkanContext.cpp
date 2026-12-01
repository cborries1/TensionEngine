#include "Tension/Renderer/GraphicsContext.h"

#include "Tension/Core/Log.h"
#include "Tension/Platform/Window.h"

#define VULKAN_HPP_DISPATCH_LOADER_DYNAMIC 1
#include <vulkan/vulkan.hpp>
VULKAN_HPP_DEFAULT_DISPATCH_LOADER_DYNAMIC_STORAGE

#include <nvrhi/validation.h>
#include <nvrhi/vulkan.h>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <algorithm>
#include <cstring>
#include <deque>
#include <exception>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace Tension
{

	namespace
	{

		const char* ResultName(VkResult result)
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
				case VK_ERROR_DEVICE_LOST:
					return "device lost";
				case VK_ERROR_LAYER_NOT_PRESENT:
					return "layer not present";
				case VK_ERROR_EXTENSION_NOT_PRESENT:
					return "extension not present";
				case VK_ERROR_FEATURE_NOT_PRESENT:
					return "feature not present";
				case VK_ERROR_INCOMPATIBLE_DRIVER:
					return "incompatible driver";
				case VK_ERROR_SURFACE_LOST_KHR:
					return "surface lost";
				case VK_ERROR_OUT_OF_DATE_KHR:
					return "swapchain out of date";
				default:
					return "unknown Vulkan error";
			}
		}

		// Collects NVRHI and validation messages. Errors are logged when they arrive and kept for TakeErrors.
		class MessageCollector final : public nvrhi::IMessageCallback
		{
		public:
			void message(nvrhi::MessageSeverity severity, const char* text) override
			{
				const char* message = text != nullptr ? text : "";
				switch (severity)
				{
					case nvrhi::MessageSeverity::Error:
					case nvrhi::MessageSeverity::Fatal:
					{
						TN_CORE_ERROR("Graphics: {}", message);
						std::lock_guard lock(m_Mutex);
						if (m_Errors.size() < 4096)
						{
							if (!m_Errors.empty())
								m_Errors += '\n';
							m_Errors += message;
						}
						break;
					}
					case nvrhi::MessageSeverity::Warning:
						TN_CORE_WARN("Graphics: {}", message);
						break;
					default:
						break;
				}
			}

			std::string Take()
			{
				std::lock_guard lock(m_Mutex);
				std::string errors;
				errors.swap(m_Errors);
				return errors;
			}

		private:
			std::mutex m_Mutex;
			std::string m_Errors;
		};

		VKAPI_ATTR VkBool32 VKAPI_CALL DebugMessenger(VkDebugUtilsMessageSeverityFlagBitsEXT severity,
													  VkDebugUtilsMessageTypeFlagsEXT type,
													  const VkDebugUtilsMessengerCallbackDataEXT* data, void* user)
		{
			(void)type;
			auto* collector = static_cast<MessageCollector*>(user);
			if (collector == nullptr || data == nullptr || data->pMessage == nullptr)
				return VK_FALSE;

			if ((severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) != 0)
				collector->message(nvrhi::MessageSeverity::Error, data->pMessage);
			else if ((severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) != 0)
				collector->message(nvrhi::MessageSeverity::Warning, data->pMessage);
			return VK_FALSE;
		}

		bool HasExtension(const std::vector<VkExtensionProperties>& available, const char* name)
		{
			return std::any_of(available.begin(), available.end(), [&](const VkExtensionProperties& extension)
							   { return std::strcmp(extension.extensionName, name) == 0; });
		}

		// The loader library stays loaded for the life of the process once any context opened it.
		vk::detail::DynamicLoader* s_Loader = nullptr;

		bool LoadVulkan(std::string& error)
		{
			if (s_Loader != nullptr)
				return true;

			try
			{
				s_Loader = new vk::detail::DynamicLoader();
			}
			catch (const std::exception& exception)
			{
				error = std::string("Vulkan driver was not found (") + exception.what() +
						"). Install a current GPU driver that supports Vulkan 1.2.";
				return false;
			}

			auto getInstanceProcAddr = s_Loader->getProcAddress<PFN_vkGetInstanceProcAddr>("vkGetInstanceProcAddr");
			if (getInstanceProcAddr == nullptr)
			{
				delete s_Loader;
				s_Loader = nullptr;
				error = "Vulkan loader does not export vkGetInstanceProcAddr";
				return false;
			}

			VULKAN_HPP_DEFAULT_DISPATCHER.init(getInstanceProcAddr);
			return true;
		}

		const auto& Vk()
		{
			return VULKAN_HPP_DEFAULT_DISPATCHER;
		}

	} // namespace

	class VulkanContext final : public GraphicsContext
	{
	public:
		VulkanContext() = default;
		~VulkanContext() override;

		bool Initialize(const GraphicsContextSpec& spec, std::string& error);

		nvrhi::IDevice* GetDevice() const override
		{
			return m_Device;
		}
		std::string_view GetAdapterName() const override
		{
			return m_AdapterName;
		}
		bool HasSwapchain() const override
		{
			return m_Window != nullptr;
		}

		bool BeginFrame() override;
		void Present() override;

		nvrhi::ITexture* GetBackBuffer() const override
		{
			return m_FrameAcquired ? m_SwapchainImages[m_ImageIndex].Texture.Get() : nullptr;
		}
		nvrhi::IFramebuffer* GetBackBufferFramebuffer() const override
		{
			return m_FrameAcquired ? m_SwapchainImages[m_ImageIndex].Framebuffer.Get() : nullptr;
		}
		std::uint32_t GetBackBufferWidth() const override
		{
			return m_SwapchainExtent.width;
		}
		std::uint32_t GetBackBufferHeight() const override
		{
			return m_SwapchainExtent.height;
		}

		void SetVSync(bool enabled) override
		{
			if (m_VSync != enabled)
			{
				m_VSync = enabled;
				m_SwapchainDirty = true;
			}
		}
		bool IsVSync() const override
		{
			return m_VSync;
		}
		void WaitIdle() override
		{
			if (m_Device)
				m_Device->waitForIdle();
		}
		std::string TakeErrors() override
		{
			return m_Messages.Take();
		}

	private:
		struct SwapchainImage
		{
			nvrhi::TextureHandle Texture;
			nvrhi::FramebufferHandle Framebuffer;
			VkSemaphore PresentSemaphore = VK_NULL_HANDLE;
		};

		bool CreateInstance(bool validation, std::string& error);
		bool PickPhysicalDevice(std::string& error);
		bool CreateLogicalDevice(std::string& error);
		bool CreateSwapchain(std::string& error);
		void DestroySwapchain();
		bool RecreateSwapchain();

		Window* m_Window = nullptr;
		bool m_VSync = true;
		bool m_SwapchainDirty = false;

		VkInstance m_Instance = VK_NULL_HANDLE;
		VkDebugUtilsMessengerEXT m_DebugMessenger = VK_NULL_HANDLE;
		VkSurfaceKHR m_Surface = VK_NULL_HANDLE;
		VkPhysicalDevice m_PhysicalDevice = VK_NULL_HANDLE;
		VkDevice m_VulkanDevice = VK_NULL_HANDLE;
		VkQueue m_Queue = VK_NULL_HANDLE;
		std::uint32_t m_QueueFamily = 0;
		std::string m_AdapterName;
		std::vector<std::string> m_InstanceExtensions;
		std::vector<std::string> m_DeviceExtensions;

		MessageCollector m_Messages;
		nvrhi::DeviceHandle m_Device;
		nvrhi::vulkan::IDevice* m_VulkanNvrhi = nullptr;

		VkSwapchainKHR m_Swapchain = VK_NULL_HANDLE;
		VkFormat m_SwapchainFormat = VK_FORMAT_UNDEFINED;
		nvrhi::Format m_SwapchainNvrhiFormat = nvrhi::Format::UNKNOWN;
		VkExtent2D m_SwapchainExtent{0, 0};
		std::vector<SwapchainImage> m_SwapchainImages;
		std::vector<VkSemaphore> m_AcquireSemaphores;
		std::uint32_t m_AcquireIndex = 0;
		std::uint32_t m_ImageIndex = 0;
		bool m_FrameAcquired = false;

		nvrhi::CommandListHandle m_SignalCommands;
		std::deque<nvrhi::EventQueryHandle> m_FramesInFlight;
		std::vector<nvrhi::EventQueryHandle> m_QueryPool;
	};

	VulkanContext::~VulkanContext()
	{
		if (m_Device)
			m_Device->waitForIdle();

		m_FramesInFlight.clear();
		m_QueryPool.clear();
		m_SignalCommands = nullptr;
		DestroySwapchain();
		m_VulkanNvrhi = nullptr;
		m_Device = nullptr;

		if (m_VulkanDevice != VK_NULL_HANDLE)
			Vk().vkDestroyDevice(m_VulkanDevice, nullptr);
		if (m_Surface != VK_NULL_HANDLE)
			Vk().vkDestroySurfaceKHR(m_Instance, m_Surface, nullptr);
		if (m_DebugMessenger != VK_NULL_HANDLE)
			Vk().vkDestroyDebugUtilsMessengerEXT(m_Instance, m_DebugMessenger, nullptr);
		if (m_Instance != VK_NULL_HANDLE)
			Vk().vkDestroyInstance(m_Instance, nullptr);
	}

	bool VulkanContext::Initialize(const GraphicsContextSpec& spec, std::string& error)
	{
		m_Window = spec.TargetWindow;
		m_VSync = spec.VSync;

		if (!LoadVulkan(error))
			return false;
		if (!CreateInstance(spec.Validation, error))
			return false;

		if (m_Window != nullptr)
		{
			auto* handle = static_cast<GLFWwindow*>(m_Window->GetNativeHandle());
			const VkResult result = glfwCreateWindowSurface(m_Instance, handle, nullptr, &m_Surface);
			if (result != VK_SUCCESS)
			{
				error = std::string("Window surface creation failed: ") + ResultName(result);
				return false;
			}
		}

		if (!PickPhysicalDevice(error) || !CreateLogicalDevice(error))
			return false;

		std::vector<const char*> instanceExtensions;
		for (const std::string& name : m_InstanceExtensions)
			instanceExtensions.push_back(name.c_str());
		std::vector<const char*> deviceExtensions;
		for (const std::string& name : m_DeviceExtensions)
			deviceExtensions.push_back(name.c_str());

		nvrhi::vulkan::DeviceDesc description;
		description.errorCB = &m_Messages;
		description.instance = m_Instance;
		description.physicalDevice = m_PhysicalDevice;
		description.device = m_VulkanDevice;
		description.graphicsQueue = m_Queue;
		description.graphicsQueueIndex = static_cast<int>(m_QueueFamily);
		description.instanceExtensions = instanceExtensions.data();
		description.numInstanceExtensions = instanceExtensions.size();
		description.deviceExtensions = deviceExtensions.data();
		description.numDeviceExtensions = deviceExtensions.size();

		try
		{
			nvrhi::vulkan::DeviceHandle device = nvrhi::vulkan::createDevice(description);
			if (!device)
			{
				error = "NVRHI device creation failed";
				return false;
			}
			m_VulkanNvrhi = device.Get();
			m_Device = device;
			if (spec.Validation)
				m_Device = nvrhi::validation::createValidationLayer(m_Device);
		}
		catch (const std::exception& exception)
		{
			error = std::string("NVRHI device creation failed: ") + exception.what();
			return false;
		}

		m_SignalCommands = m_Device->createCommandList();

		if (m_Window != nullptr && !CreateSwapchain(error))
			return false;

		TN_CORE_INFO("Graphics device: {}", m_AdapterName);
		return true;
	}

	bool VulkanContext::CreateInstance(bool validation, std::string& error)
	{
		std::uint32_t apiVersion = VK_API_VERSION_1_2;
		if (Vk().vkEnumerateInstanceVersion != nullptr)
		{
			std::uint32_t supported = VK_API_VERSION_1_0;
			Vk().vkEnumerateInstanceVersion(&supported);
			if (supported < VK_API_VERSION_1_2)
			{
				error = "The Vulkan driver supports only Vulkan " + std::to_string(VK_API_VERSION_MAJOR(supported)) +
						"." + std::to_string(VK_API_VERSION_MINOR(supported)) + ". Tension needs Vulkan 1.2.";
				return false;
			}
			apiVersion = supported >= VK_API_VERSION_1_3 ? VK_API_VERSION_1_3 : VK_API_VERSION_1_2;
		}

		std::uint32_t extensionCount = 0;
		Vk().vkEnumerateInstanceExtensionProperties(nullptr, &extensionCount, nullptr);
		std::vector<VkExtensionProperties> available(extensionCount);
		Vk().vkEnumerateInstanceExtensionProperties(nullptr, &extensionCount, available.data());

		if (m_Window != nullptr)
		{
			std::uint32_t glfwCount = 0;
			const char** glfwExtensions = glfwGetRequiredInstanceExtensions(&glfwCount);
			if (glfwExtensions == nullptr)
			{
				error = "The window system does not support Vulkan surfaces";
				return false;
			}
			for (std::uint32_t i = 0; i < glfwCount; ++i)
				m_InstanceExtensions.emplace_back(glfwExtensions[i]);
		}

		VkInstanceCreateFlags flags = 0;
		if (HasExtension(available, VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME))
		{
			m_InstanceExtensions.emplace_back(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME);
			flags |= VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR;
		}

		std::vector<const char*> layers;
		bool debugUtils = false;
		if (validation)
		{
			std::uint32_t layerCount = 0;
			Vk().vkEnumerateInstanceLayerProperties(&layerCount, nullptr);
			std::vector<VkLayerProperties> availableLayers(layerCount);
			Vk().vkEnumerateInstanceLayerProperties(&layerCount, availableLayers.data());
			const bool hasValidation =
				std::any_of(availableLayers.begin(), availableLayers.end(), [](const VkLayerProperties& layer)
							{ return std::strcmp(layer.layerName, "VK_LAYER_KHRONOS_validation") == 0; });
			if (hasValidation)
				layers.push_back("VK_LAYER_KHRONOS_validation");
			else
				TN_CORE_WARN("Vulkan validation was requested but VK_LAYER_KHRONOS_validation is not installed");

			if (HasExtension(available, VK_EXT_DEBUG_UTILS_EXTENSION_NAME))
			{
				m_InstanceExtensions.emplace_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
				debugUtils = true;
			}
		}

		for (const std::string& name : m_InstanceExtensions)
		{
			if (!HasExtension(available, name.c_str()))
			{
				error = "The Vulkan driver is missing the instance extension " + name;
				return false;
			}
		}

		std::vector<const char*> extensionNames;
		for (const std::string& name : m_InstanceExtensions)
			extensionNames.push_back(name.c_str());

		VkApplicationInfo application{};
		application.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
		application.pApplicationName = "Tension";
		application.pEngineName = "Tension";
		application.apiVersion = apiVersion;

		VkInstanceCreateInfo info{};
		info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
		info.flags = flags;
		info.pApplicationInfo = &application;
		info.enabledExtensionCount = static_cast<std::uint32_t>(extensionNames.size());
		info.ppEnabledExtensionNames = extensionNames.data();
		info.enabledLayerCount = static_cast<std::uint32_t>(layers.size());
		info.ppEnabledLayerNames = layers.data();

		const VkResult result = Vk().vkCreateInstance(&info, nullptr, &m_Instance);
		if (result != VK_SUCCESS)
		{
			error = std::string("Vulkan instance creation failed: ") + ResultName(result);
			return false;
		}
		VULKAN_HPP_DEFAULT_DISPATCHER.init(vk::Instance(m_Instance));

		if (debugUtils)
		{
			VkDebugUtilsMessengerCreateInfoEXT messenger{};
			messenger.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
			messenger.messageSeverity =
				VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
			messenger.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
									VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
									VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
			messenger.pfnUserCallback = &DebugMessenger;
			messenger.pUserData = &m_Messages;
			Vk().vkCreateDebugUtilsMessengerEXT(m_Instance, &messenger, nullptr, &m_DebugMessenger);
		}

		return true;
	}

	bool VulkanContext::PickPhysicalDevice(std::string& error)
	{
		std::uint32_t count = 0;
		Vk().vkEnumeratePhysicalDevices(m_Instance, &count, nullptr);
		if (count == 0)
		{
			error = "No GPU with Vulkan support was found";
			return false;
		}
		std::vector<VkPhysicalDevice> devices(count);
		Vk().vkEnumeratePhysicalDevices(m_Instance, &count, devices.data());

		int bestScore = -1;
		std::string rejection;
		for (VkPhysicalDevice candidate : devices)
		{
			VkPhysicalDeviceProperties properties{};
			Vk().vkGetPhysicalDeviceProperties(candidate, &properties);
			if (properties.apiVersion < VK_API_VERSION_1_2)
			{
				rejection = std::string(properties.deviceName) + " supports only Vulkan 1.0 or 1.1";
				continue;
			}

			VkPhysicalDeviceVulkan12Features features12{};
			features12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
			VkPhysicalDeviceFeatures2 features{};
			features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
			features.pNext = &features12;
			Vk().vkGetPhysicalDeviceFeatures2(candidate, &features);
			if (features12.timelineSemaphore != VK_TRUE)
			{
				rejection = std::string(properties.deviceName) + " does not support timeline semaphores";
				continue;
			}

			std::uint32_t extensionCount = 0;
			Vk().vkEnumerateDeviceExtensionProperties(candidate, nullptr, &extensionCount, nullptr);
			std::vector<VkExtensionProperties> extensions(extensionCount);
			Vk().vkEnumerateDeviceExtensionProperties(candidate, nullptr, &extensionCount, extensions.data());
			if (m_Surface != VK_NULL_HANDLE && !HasExtension(extensions, VK_KHR_SWAPCHAIN_EXTENSION_NAME))
			{
				rejection = std::string(properties.deviceName) + " cannot present to a window";
				continue;
			}

			std::uint32_t familyCount = 0;
			Vk().vkGetPhysicalDeviceQueueFamilyProperties(candidate, &familyCount, nullptr);
			std::vector<VkQueueFamilyProperties> families(familyCount);
			Vk().vkGetPhysicalDeviceQueueFamilyProperties(candidate, &familyCount, families.data());
			std::optional<std::uint32_t> family;
			for (std::uint32_t index = 0; index < familyCount; ++index)
			{
				const VkQueueFlags required = VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT;
				if ((families[index].queueFlags & required) != required)
					continue;
				if (m_Surface != VK_NULL_HANDLE)
				{
					VkBool32 present = VK_FALSE;
					Vk().vkGetPhysicalDeviceSurfaceSupportKHR(candidate, index, m_Surface, &present);
					if (present != VK_TRUE)
						continue;
				}
				family = index;
				break;
			}
			if (!family)
			{
				rejection = std::string(properties.deviceName) + " has no graphics queue that can present";
				continue;
			}

			int score = 1;
			if (properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU)
				score = 3;
			else if (properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU)
				score = 2;
			if (score > bestScore)
			{
				bestScore = score;
				m_PhysicalDevice = candidate;
				m_QueueFamily = *family;
				m_AdapterName = properties.deviceName;
			}
		}

		if (m_PhysicalDevice == VK_NULL_HANDLE)
		{
			error = rejection.empty() ? "No usable GPU was found" : "No usable GPU was found: " + rejection;
			return false;
		}
		return true;
	}

	bool VulkanContext::CreateLogicalDevice(std::string& error)
	{
		std::uint32_t extensionCount = 0;
		Vk().vkEnumerateDeviceExtensionProperties(m_PhysicalDevice, nullptr, &extensionCount, nullptr);
		std::vector<VkExtensionProperties> available(extensionCount);
		Vk().vkEnumerateDeviceExtensionProperties(m_PhysicalDevice, nullptr, &extensionCount, available.data());

		if (m_Surface != VK_NULL_HANDLE)
			m_DeviceExtensions.emplace_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
		// MoltenVK requires the portability subset to be enabled when it is advertised.
		if (HasExtension(available, "VK_KHR_portability_subset"))
			m_DeviceExtensions.emplace_back("VK_KHR_portability_subset");

		VkPhysicalDeviceFeatures supported{};
		Vk().vkGetPhysicalDeviceFeatures(m_PhysicalDevice, &supported);

		VkPhysicalDeviceVulkan12Features features12{};
		features12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
		features12.timelineSemaphore = VK_TRUE;

		VkPhysicalDeviceFeatures2 features{};
		features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
		features.pNext = &features12;
		features.features.samplerAnisotropy = supported.samplerAnisotropy;
		features.features.fillModeNonSolid = supported.fillModeNonSolid;
		features.features.independentBlend = supported.independentBlend;
		features.features.imageCubeArray = supported.imageCubeArray;

		const float priority = 1.0f;
		VkDeviceQueueCreateInfo queue{};
		queue.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
		queue.queueFamilyIndex = m_QueueFamily;
		queue.queueCount = 1;
		queue.pQueuePriorities = &priority;

		std::vector<const char*> extensionNames;
		for (const std::string& name : m_DeviceExtensions)
			extensionNames.push_back(name.c_str());

		VkDeviceCreateInfo info{};
		info.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
		info.pNext = &features;
		info.queueCreateInfoCount = 1;
		info.pQueueCreateInfos = &queue;
		info.enabledExtensionCount = static_cast<std::uint32_t>(extensionNames.size());
		info.ppEnabledExtensionNames = extensionNames.data();

		const VkResult result = Vk().vkCreateDevice(m_PhysicalDevice, &info, nullptr, &m_VulkanDevice);
		if (result != VK_SUCCESS)
		{
			error = std::string("Vulkan device creation failed: ") + ResultName(result);
			return false;
		}
		VULKAN_HPP_DEFAULT_DISPATCHER.init(vk::Device(m_VulkanDevice));
		Vk().vkGetDeviceQueue(m_VulkanDevice, m_QueueFamily, 0, &m_Queue);
		return true;
	}

	bool VulkanContext::CreateSwapchain(std::string& error)
	{
		VkSurfaceCapabilitiesKHR capabilities{};
		Vk().vkGetPhysicalDeviceSurfaceCapabilitiesKHR(m_PhysicalDevice, m_Surface, &capabilities);

		std::uint32_t width = m_Window->GetWidth();
		std::uint32_t height = m_Window->GetHeight();
		if (capabilities.currentExtent.width != UINT32_MAX)
		{
			width = capabilities.currentExtent.width;
			height = capabilities.currentExtent.height;
		}
		width = std::clamp(width, capabilities.minImageExtent.width, capabilities.maxImageExtent.width);
		height = std::clamp(height, capabilities.minImageExtent.height, capabilities.maxImageExtent.height);
		if (width == 0 || height == 0)
		{
			m_SwapchainExtent = {0, 0};
			return true;
		}

		std::uint32_t formatCount = 0;
		Vk().vkGetPhysicalDeviceSurfaceFormatsKHR(m_PhysicalDevice, m_Surface, &formatCount, nullptr);
		std::vector<VkSurfaceFormatKHR> formats(formatCount);
		Vk().vkGetPhysicalDeviceSurfaceFormatsKHR(m_PhysicalDevice, m_Surface, &formatCount, formats.data());
		// Dear ImGui and the tonemap pass write display-encoded values, so the swapchain is UNORM.
		VkSurfaceFormatKHR chosen{VK_FORMAT_UNDEFINED, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR};
		for (const VkSurfaceFormatKHR& format : formats)
		{
			if ((format.format == VK_FORMAT_B8G8R8A8_UNORM || format.format == VK_FORMAT_R8G8B8A8_UNORM) &&
				format.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
			{
				chosen = format;
				break;
			}
		}
		if (chosen.format == VK_FORMAT_UNDEFINED)
		{
			error = "The window surface does not support an 8-bit UNORM format";
			return false;
		}
		m_SwapchainFormat = chosen.format;
		m_SwapchainNvrhiFormat =
			chosen.format == VK_FORMAT_B8G8R8A8_UNORM ? nvrhi::Format::BGRA8_UNORM : nvrhi::Format::RGBA8_UNORM;

		std::uint32_t modeCount = 0;
		Vk().vkGetPhysicalDeviceSurfacePresentModesKHR(m_PhysicalDevice, m_Surface, &modeCount, nullptr);
		std::vector<VkPresentModeKHR> modes(modeCount);
		Vk().vkGetPhysicalDeviceSurfacePresentModesKHR(m_PhysicalDevice, m_Surface, &modeCount, modes.data());
		VkPresentModeKHR presentMode = VK_PRESENT_MODE_FIFO_KHR;
		if (!m_VSync)
		{
			if (std::find(modes.begin(), modes.end(), VK_PRESENT_MODE_MAILBOX_KHR) != modes.end())
				presentMode = VK_PRESENT_MODE_MAILBOX_KHR;
			else if (std::find(modes.begin(), modes.end(), VK_PRESENT_MODE_IMMEDIATE_KHR) != modes.end())
				presentMode = VK_PRESENT_MODE_IMMEDIATE_KHR;
		}

		std::uint32_t imageCount = std::max(capabilities.minImageCount + 1, 3u);
		if (capabilities.maxImageCount > 0)
			imageCount = std::min(imageCount, capabilities.maxImageCount);

		VkSwapchainCreateInfoKHR info{};
		info.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
		info.surface = m_Surface;
		info.minImageCount = imageCount;
		info.imageFormat = chosen.format;
		info.imageColorSpace = chosen.colorSpace;
		info.imageExtent = {width, height};
		info.imageArrayLayers = 1;
		info.imageUsage =
			VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
		info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
		info.preTransform = capabilities.currentTransform;
		info.compositeAlpha = (capabilities.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR) != 0
								  ? VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR
								  : VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
		info.presentMode = presentMode;
		info.clipped = VK_TRUE;

		VkResult result = Vk().vkCreateSwapchainKHR(m_VulkanDevice, &info, nullptr, &m_Swapchain);
		if (result != VK_SUCCESS)
		{
			error = std::string("Swapchain creation failed: ") + ResultName(result);
			return false;
		}
		m_SwapchainExtent = {width, height};

		std::uint32_t count = 0;
		Vk().vkGetSwapchainImagesKHR(m_VulkanDevice, m_Swapchain, &count, nullptr);
		std::vector<VkImage> images(count);
		Vk().vkGetSwapchainImagesKHR(m_VulkanDevice, m_Swapchain, &count, images.data());

		VkSemaphoreCreateInfo semaphoreInfo{};
		semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
		m_SwapchainImages.resize(count);
		for (std::uint32_t index = 0; index < count; ++index)
		{
			nvrhi::TextureDesc desc;
			desc.setWidth(width)
				.setHeight(height)
				.setFormat(m_SwapchainNvrhiFormat)
				.setIsRenderTarget(true)
				.setDebugName("SwapchainImage")
				.setInitialState(nvrhi::ResourceStates::Present)
				.setKeepInitialState(true);
			SwapchainImage& image = m_SwapchainImages[index];
			image.Texture = m_Device->createHandleForNativeTexture(nvrhi::ObjectTypes::VK_Image,
																   nvrhi::Object(images[index]), desc);
			image.Framebuffer = m_Device->createFramebuffer(nvrhi::FramebufferDesc().addColorAttachment(image.Texture));
			Vk().vkCreateSemaphore(m_VulkanDevice, &semaphoreInfo, nullptr, &image.PresentSemaphore);
		}

		m_AcquireSemaphores.resize(count + 1);
		for (VkSemaphore& semaphore : m_AcquireSemaphores)
			Vk().vkCreateSemaphore(m_VulkanDevice, &semaphoreInfo, nullptr, &semaphore);
		m_AcquireIndex = 0;
		m_SwapchainDirty = false;
		return true;
	}

	void VulkanContext::DestroySwapchain()
	{
		if (m_VulkanDevice == VK_NULL_HANDLE)
			return;

		if (m_Device)
			m_Device->waitForIdle();

		for (SwapchainImage& image : m_SwapchainImages)
		{
			image.Framebuffer = nullptr;
			image.Texture = nullptr;
			if (image.PresentSemaphore != VK_NULL_HANDLE)
				Vk().vkDestroySemaphore(m_VulkanDevice, image.PresentSemaphore, nullptr);
		}
		m_SwapchainImages.clear();
		for (VkSemaphore semaphore : m_AcquireSemaphores)
			Vk().vkDestroySemaphore(m_VulkanDevice, semaphore, nullptr);
		m_AcquireSemaphores.clear();

		if (m_Swapchain != VK_NULL_HANDLE)
		{
			Vk().vkDestroySwapchainKHR(m_VulkanDevice, m_Swapchain, nullptr);
			m_Swapchain = VK_NULL_HANDLE;
		}
	}

	bool VulkanContext::RecreateSwapchain()
	{
		DestroySwapchain();
		std::string error;
		if (!CreateSwapchain(error))
		{
			TN_CORE_ERROR("{}", error);
			return false;
		}
		return true;
	}

	bool VulkanContext::BeginFrame()
	{
		m_FrameAcquired = false;
		if (m_Window == nullptr)
			return true;

		const std::uint32_t width = m_Window->GetWidth();
		const std::uint32_t height = m_Window->GetHeight();
		if (width == 0 || height == 0)
			return false;

		if (m_SwapchainDirty || m_Swapchain == VK_NULL_HANDLE || width != m_SwapchainExtent.width ||
			height != m_SwapchainExtent.height)
		{
			if (!RecreateSwapchain() || m_Swapchain == VK_NULL_HANDLE)
				return false;
		}

		for (int attempt = 0; attempt < 2; ++attempt)
		{
			VkSemaphore acquire = m_AcquireSemaphores[m_AcquireIndex];
			const VkResult result = Vk().vkAcquireNextImageKHR(m_VulkanDevice, m_Swapchain, UINT64_MAX, acquire,
															   VK_NULL_HANDLE, &m_ImageIndex);
			if (result == VK_ERROR_OUT_OF_DATE_KHR)
			{
				if (!RecreateSwapchain() || m_Swapchain == VK_NULL_HANDLE)
					return false;
				continue;
			}
			if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR)
			{
				TN_CORE_ERROR("Swapchain image acquisition failed: {}", ResultName(result));
				return false;
			}

			m_AcquireIndex = (m_AcquireIndex + 1) % static_cast<std::uint32_t>(m_AcquireSemaphores.size());
			m_VulkanNvrhi->queueWaitForSemaphore(nvrhi::CommandQueue::Graphics, acquire, 0);
			m_FrameAcquired = true;
			return true;
		}
		return false;
	}

	void VulkanContext::Present()
	{
		if (m_Window != nullptr && m_FrameAcquired)
		{
			SwapchainImage& image = m_SwapchainImages[m_ImageIndex];
			m_VulkanNvrhi->queueSignalSemaphore(nvrhi::CommandQueue::Graphics, image.PresentSemaphore, 0);

			// The wait and signal attach to the next submission, so submit an empty list to carry them.
			m_SignalCommands->open();
			m_SignalCommands->close();
			m_Device->executeCommandList(m_SignalCommands);

			VkPresentInfoKHR info{};
			info.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
			info.waitSemaphoreCount = 1;
			info.pWaitSemaphores = &image.PresentSemaphore;
			info.swapchainCount = 1;
			info.pSwapchains = &m_Swapchain;
			info.pImageIndices = &m_ImageIndex;
			const VkResult result = Vk().vkQueuePresentKHR(m_Queue, &info);
			if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR)
				m_SwapchainDirty = true;
			else if (result != VK_SUCCESS)
				TN_CORE_ERROR("Present failed: {}", ResultName(result));
			m_FrameAcquired = false;
		}

		// Limit the CPU to MaxFramesInFlight frames ahead of the GPU.
		while (m_FramesInFlight.size() >= MaxFramesInFlight)
		{
			nvrhi::EventQueryHandle query = m_FramesInFlight.front();
			m_FramesInFlight.pop_front();
			m_Device->waitEventQuery(query);
			m_QueryPool.push_back(query);
		}

		nvrhi::EventQueryHandle query;
		if (!m_QueryPool.empty())
		{
			query = m_QueryPool.back();
			m_QueryPool.pop_back();
			m_Device->resetEventQuery(query);
		}
		else
			query = m_Device->createEventQuery();
		m_Device->setEventQuery(query, nvrhi::CommandQueue::Graphics);
		m_FramesInFlight.push_back(query);

		m_Device->runGarbageCollection();
	}

	std::unique_ptr<GraphicsContext> GraphicsContext::Create(const GraphicsContextSpec& spec, std::string& error)
	{
		auto context = std::make_unique<VulkanContext>();
		if (!context->Initialize(spec, error))
			return nullptr;
		return context;
	}

} // namespace Tension
