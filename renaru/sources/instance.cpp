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
	namespace handle {
		std::expected<Instance*, Error> createInstance(const std::string_view name, const uint32_t version) {
			assert(!name.empty() && "Instance name cannot be empty");
			assert(version != 0 && "Instance version cannot be zero");

			auto handle = static_cast<Instance*>(std::malloc(sizeof(Instance)));
			if (!handle) {
				return std::unexpected{ Error{ Error::Code::MemoryAllocationFailed } };
			}

			const vk::detail::DynamicLoader loader{};
			const auto vkGetInstanceProcAddr = loader.getProcAddress<PFN_vkGetInstanceProcAddr>("vkGetInstanceProcAddr");
			if (!vkGetInstanceProcAddr) {
				std::free(handle);
				return std::unexpected{ Error{ Error::Code::InstanceLoadFeaturesFailed } };
			}

			vk::detail::DispatchLoaderDynamic dispatcher{ vkGetInstanceProcAddr };

			const auto instanceVersion = vk::enumerateInstanceVersion(dispatcher);

			const auto extensions = vk::enumerateInstanceExtensionProperties(nullptr, dispatcher);
			if (extensions.result != vk::Result::eSuccess) {
				std::free(handle);
				return std::unexpected{ Error{ .code = Error::Code::InstanceVersionEnumerationFailed } };
			}
			const auto layers = vk::enumerateInstanceLayerProperties(dispatcher);
			if (layers.result != vk::Result::eSuccess) {
				std::free(handle);
				return std::unexpected{ Error{ .code = Error::Code::InstanceVersionEnumerationFailed } };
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
				std::free(handle);
				return std::unexpected{ Error{ .code = Error::Code::InstanceCreateFailed } };
			}
			dispatcher.init(instance);

			vk::DebugUtilsMessengerEXT debugMessenger{};
			#ifndef NDEBUG
			constexpr vk::DebugUtilsMessageSeverityFlagsEXT severity =
				vk::DebugUtilsMessageSeverityFlagBitsEXT::eVerbose |
				vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning |
				vk::DebugUtilsMessageSeverityFlagBitsEXT::eError;

			constexpr vk::DebugUtilsMessageTypeFlagsEXT type =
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
				std::free(handle);
				return std::unexpected{ Error{ .code = Error::Code::InstanceCreateFailed } };
			}

			handle->instance_ = instance;
			handle->debugMessenger_ = debugMessenger;
			handle->dispatcher_ = dispatcher;

#ifndef NDEBUG
			std::println(stdout, "Vulkan instance created successfully.");
#endif

			#endif

		}
		void destroyInstance(Instance* pInstance) noexcept {
			if (!pInstance) return;
			if (pInstance->debugMessenger_) pInstance->instance_.destroyDebugUtilsMessengerEXT(pInstance->debugMessenger_, nullptr, pInstance->dispatcher_);
			if (pInstance->instance_) pInstance->instance_.destroy(nullptr, pInstance->dispatcher_);

#ifndef NDEBUG
			std::println(stdout, "Vulkan instance destroyed successfully.");
#endif

		}
		std::expected<Surface*, Error> instanceCreateSurface(Instance* pInstance, winaru::handle::Window* pWindow) {

		}
		void instanceDestroySurface(Surface*) {

		}
	}
	Instance::Instance(const vk::Instance instance, const vk::DebugUtilsMessengerEXT debugMessenger, const vk::detail::DispatchLoaderDynamic dispatcher)
		: instance_(instance), debugMessenger_(debugMessenger), dispatcher_(dispatcher)
	{
	}
	Instance::~Instance() noexcept {
		if (debugMessenger_) {
			instance_.destroyDebugUtilsMessengerEXT(debugMessenger_, nullptr, dispatcher_);
		}
		if (instance_) {
			instance_.destroy(nullptr, dispatcher_);
		}
	}
	void Instance::destroy() noexcept {
		if (!instance_) return;
		if (debugMessenger_) {
			instance_.destroyDebugUtilsMessengerEXT(debugMessenger_, nullptr, dispatcher_);
			debugMessenger_ = VK_NULL_HANDLE;
		}
		instance_.destroy(nullptr, dispatcher_);
		instance_ = VK_NULL_HANDLE;
	}
	uint32_t makeVersion(const uint32_t major, const uint32_t minor, const uint32_t patch) {
		return VK_MAKE_VERSION(major, minor, patch);
	}
	ResultInstance createInstance(const std::string_view name, const uint32_t version) {

	}
}
