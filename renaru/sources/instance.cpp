module;
#include <vulkan/vulkan.hpp>
#include <algorithm>
#include <cassert>
#include <cstring>
#include <print>
#include <string>
#include <utility>
#include <vector>

module renaru;
import renaru.Instance;
import renaru.Error;

namespace renaru {
	Instance::Instance(vk::Instance instance, vk::DebugUtilsMessengerEXT debugMessenger, vk::detail::DispatchLoaderDynamic dispatcher)
		: dispatcher_(dispatcher), instance_(instance), debugMessenger_(debugMessenger)
	{
#ifndef NDEBUG
		std::println(stdout, "Vulkan instance created successfully.");
#endif
	}
	Instance::~Instance() noexcept {
		if (debugMessenger_) {
			instance_.destroyDebugUtilsMessengerEXT(debugMessenger_, nullptr, dispatcher_);
		}
		if (instance_) {
			instance_.destroy(nullptr, dispatcher_);
		}
#ifndef NDEBUG
		std::println(stdout, "Vulkan instance destroyed successfully.");
#endif
	}
	Instance::Instance(Instance&& other) noexcept
		: dispatcher_(std::exchange(other.dispatcher_, {})),
		  instance_(std::exchange(other.instance_, {})),
		  debugMessenger_(std::exchange(other.debugMessenger_, {})) {}
	Instance& Instance::operator=(Instance&& other) noexcept {
		if (this != &other) {
			if (debugMessenger_) {
				instance_.destroyDebugUtilsMessengerEXT(debugMessenger_, nullptr, dispatcher_);
			}
			if (instance_) {
				instance_.destroy(nullptr, dispatcher_);
			}
			dispatcher_ = std::exchange(other.dispatcher_, {});
			instance_ = std::exchange(other.instance_, {});
			debugMessenger_ = std::exchange(other.debugMessenger_, {});
		}
		return *this;
	}
	uint32_t makeVersion(uint32_t major, uint32_t minor, uint32_t patch) {
		return VK_MAKE_VERSION(major, minor, patch);
	}
	ResultInstance createInstance(std::string_view name, uint32_t version) {
		assert(!name.empty() && "Instance name cannot be empty");
		assert(version != 0 && "Instance version cannot be zero");

		static vk::detail::DynamicLoader loader{};
		auto vkGetInstanceProcAddr = loader.getProcAddress<PFN_vkGetInstanceProcAddr>("vkGetInstanceProcAddr");
		if (!vkGetInstanceProcAddr) {
			return std::unexpected{ Error{ Error::Code::InstanceLoadFeaturesFailed } };
		}

		vk::detail::DispatchLoaderDynamic dispatcher{ vkGetInstanceProcAddr };

		uint32_t instanceVersion{};
		std::vector<vk::ExtensionProperties> extensions;
		std::vector<vk::LayerProperties> layers;
		try {
			instanceVersion = vk::enumerateInstanceVersion(dispatcher);
			extensions = vk::enumerateInstanceExtensionProperties(nullptr, dispatcher);
			layers = vk::enumerateInstanceLayerProperties(dispatcher);
		} catch (const vk::SystemError&) {
			return std::unexpected{ Error{ Error::Code::InstanceLoadFeaturesFailed } };
		}

		if (instanceVersion == 0) {
			return std::unexpected{ Error{ Error::Code::InstanceVersionEnumerationFailed } };
		}

		auto enableExtensions = std::vector<const char*>{};
		bool debugUtilsEnabled = false;
		auto enableLayers = std::vector<const char*>{};

		for (auto extension : extensions) {
			#ifndef NDEBUG
			std::println(stdout, "Extension: {}", extension.extensionName.data());	
			#endif
			if (strcmp(extension.extensionName, "VK_KHR_win32_surface") == 0) {
				enableExtensions.push_back(extension.extensionName);
			}
			if (strcmp(extension.extensionName, VK_KHR_SURFACE_EXTENSION_NAME) == 0) {
				enableExtensions.push_back(extension.extensionName);
			}
			if (strcmp(extension.extensionName, VK_EXT_DEBUG_UTILS_EXTENSION_NAME) == 0) {
				enableExtensions.push_back(extension.extensionName);
				debugUtilsEnabled = true;
			}
		}
		for (auto layer : layers) {
			#ifndef NDEBUG
			std::println(stdout, "Layer: {}", layer.layerName.data());
			if (strcmp(layer.layerName, "VK_LAYER_KHRONOS_validation") == 0) {
				enableLayers.push_back(layer.layerName);
			}
			#endif
		}

		const std::string applicationName{ name };
		const auto appInfo = vk::ApplicationInfo(
			applicationName.c_str(),
			version,
			"Arunomesta",
			VK_MAKE_VERSION(0, 1, 0),
			instanceVersion,
			nullptr
		);

		const auto createInfo = vk::InstanceCreateInfo(
			{},
			&appInfo,
			enableLayers,
			enableExtensions,
			nullptr
		);

		vk::Instance instance{};
		if (vk::createInstance(&createInfo, nullptr, &instance, dispatcher) != vk::Result::eSuccess) {
			return std::unexpected{ Error{ Error::Code::InstanceCreateFailed } };
		}
		dispatcher.init(instance);

		vk::DebugUtilsMessengerEXT debugMessenger{};
		#ifndef NDEBUG
		vk::DebugUtilsMessageSeverityFlagsEXT severity = 
			vk::DebugUtilsMessageSeverityFlagBitsEXT::eVerbose | 
			vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning | 
			vk::DebugUtilsMessageSeverityFlagBitsEXT::eError;

		vk::DebugUtilsMessageTypeFlagsEXT type =
			vk::DebugUtilsMessageTypeFlagBitsEXT::eGeneral |
			vk::DebugUtilsMessageTypeFlagBitsEXT::eValidation |
			vk::DebugUtilsMessageTypeFlagBitsEXT::ePerformance;

		const auto debugCreateInfo = vk::DebugUtilsMessengerCreateInfoEXT(
			{}, 
			severity,
			type,
			[](VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity, VkDebugUtilsMessageTypeFlagsEXT messageTypes, const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData, void* pUserData) -> VkBool32 {
				std::println(stderr, "Validation layer: {}", pCallbackData->pMessage);
				return VK_FALSE;
			},
			nullptr,
			nullptr
		);

		if (debugUtilsEnabled
			&& instance.createDebugUtilsMessengerEXT(&debugCreateInfo, nullptr, &debugMessenger, dispatcher) != vk::Result::eSuccess) {
			instance.destroy(nullptr, dispatcher);
			return std::unexpected{ Error{ Error::Code::InstanceCreateFailed } };
		}

		#endif

		auto rinstance = Instance(instance, debugMessenger, dispatcher);

		return rinstance;
	}
}

