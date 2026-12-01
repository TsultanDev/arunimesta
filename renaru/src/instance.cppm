module;
#define VULKAN_HPP_DISPATCH_LOADER_DYNAMIC 1
#include <vulkan/vulkan.hpp>

#include <cstdint>
#include <expected>
#include <print>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

export module renaru:instance;

import winaru;
export import :error;

export namespace renaru {
    class Surface;
    class Adapter;
}

static auto libraryName = "vulkan-1.dll";
VULKAN_HPP_DEFAULT_DISPATCH_LOADER_DYNAMIC_STORAGE

export namespace renaru {
    class Instance {
        vk::Instance                _instance   = VK_NULL_HANDLE    ;
        vk::DebugUtilsMessengerEXT  _messenger  = VK_NULL_HANDLE    ;
        std::uint32_t               _apiVersion = VK_API_VERSION_1_0;

        Instance() = default;

        friend class Surface;
        friend class Adapter;

        public:
        using Result = std::expected<Instance, Error>;
            ~Instance()
            {

            }
            Instance(const Instance&) = delete;
            Instance& operator=(const Instance&) = delete;
            Instance(Instance&& sOther) noexcept = default;
            Instance& operator=(Instance&& sOther) noexcept = default;

            static Result create(const std::string& name, uint32_t version)
            {
                vk::Result result = {};
                vk::detail::DispatchLoaderDynamic dispatcher = {};
                const vk::detail::DynamicLoader loader = {};
                const auto vkGetInstanceProcAddr = loader.getProcAddress<PFN_vkGetInstanceProcAddr>("vkGetInstanceProcAddr");

                dispatcher.init(vkGetInstanceProcAddr);

                uint32_t apiVersion = VK_API_VERSION_1_0;
                result = vk::enumerateInstanceVersion(&apiVersion, dispatcher);
                if (result != vk::Result::eSuccess)
                {

                }
                auto extension = vk::enumerateInstanceLayerProperties(dispatcher);
                auto layers = vk::enumerateInstanceLayerProperties(dispatcher);



                std::vector<const char*> extensionNames = {};
                std::vector<const char*> layerNames = {};

                auto appInfo = vk::ApplicationInfo(
                    name.c_str(),
                    version,
                    "Arunimesta",
                    VK_MAKE_VERSION(0,1,0),
                    VK_API_VERSION_1_0,
                    nullptr
                );

                auto createInfo = vk::InstanceCreateInfo(
                    {},
                    &appInfo,
                    layerNames,
                    extensionNames,
                    nullptr
                );

                vk::Instance instance = VK_NULL_HANDLE;
                result = vk::createInstance(&createInfo, nullptr, &instance, dispatcher);
                if (result != vk::Result::eSuccess)
                {

                }

#ifndef NDEBUG

#endif

            }

            std::expected<Surface, Error> createSurface(const winaru::Window& sWindow);
            std::expected<Adapter, Error> requestAdapter(const Surface& sSurface);
    };
}

#ifndef NDEBUG
static VKAPI_ATTR vk::Bool32 VKAPI_CALL debugCallback(
        vk::DebugUtilsMessageSeverityFlagBitsEXT severity,
        vk::DebugUtilsMessageTypeFlagsEXT types,
        const vk::DebugUtilsMessengerCallbackDataEXT* pData,
        const void* pUserData){
    (void)severity;
    (void)types;
    (void)pUserData;
    std::println("Vulkan debug: {}", pData->pMessage);
    return VK_FALSE;
}
#endif