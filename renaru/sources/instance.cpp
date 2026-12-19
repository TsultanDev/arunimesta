module;
#include <print>
#include <string_view>
#include <cassert>
#include <expected>
#include <utility>

#define VULKAN_HPP_NO_EXCEPTIONS
#include <vulkan/vulkan.hpp>

module renaru;

namespace renaru {
	Instance::Instance(const vk::Instance instance, const vk::DebugUtilsMessengerEXT debugMessenger, const vk::detail::DispatchLoaderDynamic dispatcher)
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
		  debugMessenger_(std::exchange(other.debugMessenger_, {}))
	{

	}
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
	uint32_t makeVersion(const uint32_t major, const uint32_t minor, const uint32_t patch) {
		return VK_MAKE_VERSION(major, minor, patch);
	}
	ResultInstance createInstance(const std::string_view name, const uint32_t version) {
		assert(!name.empty() && "Instance name cannot be empty");
		assert(version != 0 && "Instance version cannot be zero");

		static vk::detail::DynamicLoader loader{};
		const auto vkGetInstanceProcAddr = loader.getProcAddress<PFN_vkGetInstanceProcAddr>("vkGetInstanceProcAddr");
		if (!vkGetInstanceProcAddr) {
			return std::unexpected{ Error{ Error::Code::InstanceLoadFeaturesFailed } };
		}

		vk::detail::DispatchLoaderDynamic dispatcher{ vkGetInstanceProcAddr };

		const auto instanceVersion = vk::enumerateInstanceVersion(dispatcher);

		auto extensions = vk::enumerateInstanceExtensionProperties(nullptr, dispatcher);
		if (extensions.result != vk::Result::eSuccess) {
			return std::unexpected{ Error{ Error::Code::InstanceVersionEnumerationFailed } };
		}
		auto layers = vk::enumerateInstanceLayerProperties(dispatcher);
		if (layers.result != vk::Result::eSuccess) {
			return std::unexpected{ Error{ Error::Code::InstanceVersionEnumerationFailed } };
		}

		auto enableExtensions = std::vector<const char*>{};
		auto enableLayers = std::vector<const char*>{};

		for (auto extension : extensions.value) {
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
			}
		}
		for (auto layer : layers.value) {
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
			"Arunimesta",
			VK_MAKE_VERSION(0, 1, 0),
			instanceVersion.value,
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
		const vk::DebugUtilsMessageSeverityFlagsEXT severity =
			vk::DebugUtilsMessageSeverityFlagBitsEXT::eVerbose |
			vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning |
			vk::DebugUtilsMessageSeverityFlagBitsEXT::eError;

		const vk::DebugUtilsMessageTypeFlagsEXT type =
			vk::DebugUtilsMessageTypeFlagBitsEXT::eGeneral |
			vk::DebugUtilsMessageTypeFlagBitsEXT::eValidation |
			vk::DebugUtilsMessageTypeFlagBitsEXT::ePerformance;

		const auto debugCreateInfo = vk::DebugUtilsMessengerCreateInfoEXT(
			{},
			severity,
			type,
			[](vk::DebugUtilsMessageSeverityFlagBitsEXT messageSeverity, vk::DebugUtilsMessageTypeFlagsEXT messageTypes, const vk::DebugUtilsMessengerCallbackDataEXT* pCallbackData, void* pUserData) -> VkBool32 {
				std::println(stderr, "Validation layer: {}", pCallbackData->pMessage);
				return VK_FALSE;
			},
			nullptr,
			nullptr
		);

		if (instance.createDebugUtilsMessengerEXT(&debugCreateInfo, nullptr, &debugMessenger, dispatcher) != vk::Result::eSuccess) {
			instance.destroy(nullptr, dispatcher);
			return std::unexpected{ Error{ Error::Code::InstanceCreateFailed } };
		}

		#endif

		return Instance(instance, debugMessenger, dispatcher);
	}
}
