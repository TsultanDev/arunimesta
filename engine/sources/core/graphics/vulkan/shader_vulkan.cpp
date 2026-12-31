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
        inline constexpr uint32_t spirvMagicNumber = 0x07230203u;
    }

    aru::base::Result<ShaderHandle> handle::Device::createShader(const ShaderDesc& desc) {
        if (baseDevice.nativeState == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }

        auto* state = static_cast<detail::DeviceNativeState*>(baseDevice.nativeState);
        if (state->device == VK_NULL_HANDLE || state->dispatch.createShaderModule == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkCreateShaderModule is not resolved on device dispatch table");
        }

        if (desc.spirvWords.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "SPIR-V shader word span must not be empty");
        }
        if (desc.spirvWords[0] != spirvMagicNumber) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid SPIR-V magic number");
        }

        const size_t codeSizeBytes = desc.spirvWords.size() * sizeof(uint32_t);

        VkShaderModuleCreateInfo createInfo{};
        createInfo.sType    = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        createInfo.codeSize = codeSizeBytes;
        createInfo.pCode    = desc.spirvWords.data();

        VkShaderModule vkShaderModule = VK_NULL_HANDLE;
        const VkResult createResult   = state->dispatch.createShaderModule(state->device, &createInfo, nullptr, &vkShaderModule);
        if (createResult != VK_SUCCESS || vkShaderModule == VK_NULL_HANDLE) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkCreateShaderModule failed: "} + std::string{detail::vkResultName(createResult)},
                static_cast<int64_t>(createResult)
            );
        }

        const ShaderRecord record{
            .nativeModule  = detail::handleToUint64(vkShaderModule),
            .codeSizeBytes = codeSizeBytes
        };

        return baseDevice.shaderPool.emplace(record);
    }

    bool handle::Device::isShaderAlive(ShaderHandle shader) const noexcept {
        return baseDevice.shaderPool.isAlive(shader);
    }

    bool handle::Device::destroyShader(ShaderHandle shader) noexcept {
        ShaderRecord* record = baseDevice.shaderPool.get(shader);
        if (record == nullptr) {
            return false;
        }

        if (baseDevice.nativeState != nullptr) {
            auto* state = static_cast<detail::DeviceNativeState*>(baseDevice.nativeState);
            if (state->device != VK_NULL_HANDLE && state->dispatch.destroyShaderModule != nullptr && record->nativeModule != 0u) {
                state->dispatch.destroyShaderModule(
                    state->device,
                    detail::uint64ToHandle<VkShaderModule>(record->nativeModule),
                    nullptr
                );
                record->nativeModule  = 0u;
                record->codeSizeBytes = 0u;
            }
        }

        return baseDevice.shaderPool.destroy(shader);
    }

    size_t handle::Device::shaderCount() const noexcept {
        return baseDevice.shaderPool.size();
    }
}
