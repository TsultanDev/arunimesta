module;
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

export module aru.core:audio.Types;

import :base.Pool;
import :math.Vec;

export namespace aru::audio {
    struct AudioClipTag {};
    using AudioClipHandle = aru::base::GenerationalHandle<AudioClipTag>;

    struct AudioVoiceTag {};
    using AudioVoiceHandle = aru::base::GenerationalHandle<AudioVoiceTag>;

    enum class AudioBackendMode : uint32_t {
        Auto = 0,
        Null = 1
    };

    enum class AttenuationModel : uint32_t {
        None        = 0,
        Inverse     = 1,
        Linear      = 2,
        Exponential = 3
    };

    struct AudioEngineDesc {
        AudioBackendMode backend{AudioBackendMode::Auto};
        uint32_t         sample_rate{48000u};
        uint32_t         channels{2u};
        uint32_t         max_voices{32u};
        float            master_volume{1.0f};
    };

    struct PcmClipDesc {
        std::span<const float> interleaved_samples{};
        uint32_t               sample_rate{48000u};
        uint32_t               channels{1u};
    };

    struct AudioPlayDesc {
        float            volume{1.0f};
        float            pitch{1.0f};
        float            pan{0.0f};
        bool             loop{false};
        bool             spatial{false};
        aru::math::Vec3  position{0.0f, 0.0f, 0.0f};
        float            min_distance{1.5f};
        float            max_distance{24.0f};
        float            rolloff{1.0f};
        AttenuationModel attenuation{AttenuationModel::Inverse};
    };

    struct AudioListenerDesc {
        aru::math::Vec3 position{0.0f, 0.0f, 0.0f};
        aru::math::Vec3 forward{0.0f, 0.0f, -1.0f};
        aru::math::Vec3 up{0.0f, 1.0f, 0.0f};
        aru::math::Vec3 velocity{0.0f, 0.0f, 0.0f};
    };

    struct AudioStats {
        uint32_t sample_rate{0u};
        uint32_t channels{0u};
        size_t   clip_count{0u};
        size_t   active_voice_count{0u};
        bool     is_null_backend{false};
        bool     muted{false};
    };
}
