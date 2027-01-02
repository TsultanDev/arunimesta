module;
#include <cstdint>
#include <string_view>

export module aru.core:audio.Engine;

import :base.Handle;
import :base.Error;
import :math.Vec;
import :audio.Types;

export namespace aru::audio {
    class AudioEngine;
    using AudioEngineHandle = aru::base::Handle<AudioEngine>;

    [[nodiscard]] aru::base::Result<AudioEngineHandle> createAudioEngine(const AudioEngineDesc& desc = {});

    class AudioEngine {
        void* native_state{nullptr};

        AudioEngine() noexcept = default;

        friend aru::base::Result<AudioEngineHandle> createAudioEngine(const AudioEngineDesc& desc);

        public:
        ~AudioEngine() noexcept;

        AudioEngine(const AudioEngine&)            = delete("Pinned engine object; manage via Handle<T>");
        AudioEngine& operator=(const AudioEngine&) = delete("Pinned engine object; manage via Handle<T>");

        AudioEngine(AudioEngine&&) noexcept            = delete("Pinned engine object; manage via Handle<T>");
        AudioEngine& operator=(AudioEngine&&) noexcept = delete("Pinned engine object; manage via Handle<T>");

        [[nodiscard]] aru::base::Result<AudioClipHandle>  loadClipFile(std::string_view file_path, bool stream = false);
        [[nodiscard]] aru::base::Result<AudioClipHandle>  createPcmClip(const PcmClipDesc& desc);
        [[nodiscard]] bool                                isClipAlive(AudioClipHandle clip) const noexcept;
        bool                                              destroyClip(AudioClipHandle clip) noexcept;

        [[nodiscard]] aru::base::Result<AudioVoiceHandle> play(AudioClipHandle clip, const AudioPlayDesc& desc = {});
        [[nodiscard]] bool                                isVoicePlaying(AudioVoiceHandle voice) const noexcept;
        bool                                              setVoiceVolume(AudioVoiceHandle voice, float volume) noexcept;
        bool                                              setVoicePitch(AudioVoiceHandle voice, float pitch) noexcept;
        bool                                              setVoicePan(AudioVoiceHandle voice, float pan) noexcept;
        bool                                              setVoicePosition(AudioVoiceHandle voice, const aru::math::Vec3& position) noexcept;
        bool                                              setVoicePosition2D(AudioVoiceHandle voice, const aru::math::Vec2& position) noexcept;
        bool                                              setVoiceLooping(AudioVoiceHandle voice, bool loop) noexcept;
        bool                                              pauseVoice(AudioVoiceHandle voice) noexcept;
        bool                                              resumeVoice(AudioVoiceHandle voice) noexcept;
        bool                                              stopVoice(AudioVoiceHandle voice) noexcept;
        void                                              stopAll() noexcept;

        void                                              setListener(const AudioListenerDesc& listener) noexcept;
        void                                              setListener2D(const aru::math::Vec2& position, float z_height = 2.0f) noexcept;
        void                                              setMasterVolume(float volume) noexcept;
        [[nodiscard]] float                               masterVolume() const noexcept;
        void                                              setMuted(bool muted) noexcept;
        [[nodiscard]] bool                                isMuted() const noexcept;
        void                                              update() noexcept;
        [[nodiscard]] AudioStats                          stats() const noexcept;
    };

    static_assert(aru::base::PinnedObject<AudioEngine>);
}
