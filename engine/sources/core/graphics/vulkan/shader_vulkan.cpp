module;
#include "vulkan_internal.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

module aru.core;

import :base.Types;
import :base.Error;
import :base.Pool;
import :graphics.Types;
import :graphics.Shader;
import :graphics.Device;

namespace aru::graphics {
    namespace {
        inline constexpr auto spirv_magic_number = uint32_t{0x07230203u};
    }

    aru::base::Result<ShaderHandle> Device::createShader(const ShaderDesc& desc) {
        if (native_state == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }

        auto* state = static_cast<detail::DeviceNativeState*>(native_state);
        if (state->device == VK_NULL_HANDLE || state->dispatch.createShaderModule == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkCreateShaderModule is not resolved on device dispatch table");
        }

        if (desc.spirv_words.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "SPIR-V shader word span must not be empty");
        }
        if (desc.spirv_words[0] != spirv_magic_number) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid SPIR-V magic number");
        }

        const auto code_size_bytes = desc.spirv_words.size() * sizeof(uint32_t);

        auto create_info     = VkShaderModuleCreateInfo{};
        create_info.sType    = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        create_info.codeSize = code_size_bytes;
        create_info.pCode    = desc.spirv_words.data();

        auto       vk_shader_module = VkShaderModule{VK_NULL_HANDLE};
        const auto create_result    = state->dispatch.createShaderModule(state->device, &create_info, nullptr, &vk_shader_module);
        if (create_result != VK_SUCCESS || vk_shader_module == VK_NULL_HANDLE) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkCreateShaderModule failed: "} + std::string{detail::vkResultName(create_result)},
                static_cast<int64_t>(create_result)
            );
        }

        const auto record = ShaderRecord{
            .native_module   = detail::handleToUint64(vk_shader_module),
            .code_size_bytes = code_size_bytes
        };

        return shader_pool.emplace(record);
    }

    bool Device::isShaderAlive(ShaderHandle shader) const noexcept {
        return shader_pool.isAlive(shader);
    }

    bool Device::destroyShader(ShaderHandle shader) noexcept {
        auto* record = shader_pool.get(shader);
        if (record == nullptr) {
            return false;
        }

        if (native_state != nullptr) {
            auto* state = static_cast<detail::DeviceNativeState*>(native_state);
            if (state->device != VK_NULL_HANDLE && state->dispatch.destroyShaderModule != nullptr && record->native_module != 0u) {
                state->dispatch.destroyShaderModule(
                    state->device,
                    detail::uint64ToHandle<VkShaderModule>(record->native_module),
                    nullptr
                );
                record->native_module   = 0u;
                record->code_size_bytes = 0u;
            }
        }

        return shader_pool.destroy(shader);
    }

    size_t Device::shaderCount() const noexcept {
        return shader_pool.size();
    }
}
