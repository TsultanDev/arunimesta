module;
#include <miniaudio.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <memory>
#include <new>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

module aru.core;

import :base.Handle;
import :base.Error;
import :base.Pool;
import :base.Log;
import :math.Vec;
import :audio.Types;
import :audio.Engine;

namespace {
    struct ClipRecord {
        bool               is_pcm{false};
        bool               stream{false};
        std::string        file_path{};
        std::vector<float> pcm_samples{};
        uint32_t           sample_rate{48000u};
        uint32_t           channels{1u};
    };

    struct VoiceData {
        aru::audio::AudioClipHandle source_clip{};
        bool                        uses_pcm_buffer{false};
        bool                        looping{false};
        bool                        paused{false};
        bool                        initialized_buffer{false};
        bool                        initialized_sound{false};
        uint64_t                    spawn_order{0u};
        ma_audio_buffer             pcm_buffer{};
        ma_sound                    sound{};

        void uninit() noexcept {
            if (initialized_sound) {
                ma_sound_uninit(&sound);
                initialized_sound = false;
            }
            if (initialized_buffer) {
                ma_audio_buffer_uninit(&pcm_buffer);
                initialized_buffer = false;
            }
        }

        ~VoiceData() noexcept {
            uninit();
        }
    };

    struct AudioEngineState {
        ma_engine                                                                 engine{};
        bool                                                                      engine_initialized{false};
        bool                                                                      is_null_backend{false};
        uint32_t                                                                  sample_rate{48000u};
        uint32_t                                                                  channels{2u};
        uint32_t                                                                  max_voices{32u};
        float                                                                     master_volume{1.0f};
        bool                                                                      muted{false};
        uint64_t                                                                  next_spawn_order{1u};
        aru::base::ResourcePool<ClipRecord, aru::audio::AudioClipTag>             clips{};
        aru::base::ResourcePool<std::unique_ptr<VoiceData>, aru::audio::AudioVoiceTag> voices{};
        std::vector<aru::audio::AudioVoiceHandle>                                 active_voice_handles{};
    };

    [[nodiscard]] constexpr float sanitizeVolume(float value) noexcept {
        return (std::isfinite(value) && value >= 0.0f) ? value : 0.0f;
    }

    [[nodiscard]] constexpr float sanitizePitch(float value) noexcept {
        if (!std::isfinite(value)) {
            return 1.0f;
        }
        return std::clamp(value, 0.1f, 4.0f);
    }

    [[nodiscard]] constexpr float sanitizePan(float value) noexcept {
        if (!std::isfinite(value)) {
            return 0.0f;
        }
        return std::clamp(value, -1.0f, 1.0f);
    }

    [[nodiscard]] constexpr ma_attenuation_model toMaAttenuation(aru::audio::AttenuationModel model) noexcept {
        switch (model) {
            case aru::audio::AttenuationModel::None:
                return ma_attenuation_model_none;
            case aru::audio::AttenuationModel::Inverse:
                return ma_attenuation_model_inverse;
            case aru::audio::AttenuationModel::Linear:
                return ma_attenuation_model_linear;
            case aru::audio::AttenuationModel::Exponential:
                return ma_attenuation_model_exponential;
            default:
                return ma_attenuation_model_inverse;
        }
    }

    [[nodiscard]] AudioEngineState* asState(void* raw) noexcept {
        return static_cast<AudioEngineState*>(raw);
    }

    void destroyVoiceAt(AudioEngineState& state, size_t active_idx) noexcept {
        const auto handle = state.active_voice_handles[active_idx];
        if (auto* ptr = state.voices.get(handle); ptr != nullptr && *ptr != nullptr) {
            (*ptr)->uninit();
        }
        static_cast<void>(state.voices.destroy(handle));
        state.active_voice_handles[active_idx] = state.active_voice_handles.back();
        state.active_voice_handles.pop_back();
    }

    void reclaimFinishedVoices(AudioEngineState& state) noexcept {
        auto i = size_t{0u};
        while (i < state.active_voice_handles.size()) {
            const auto handle = state.active_voice_handles[i];
            const auto* ptr   = state.voices.get(handle);
            if (ptr == nullptr || *ptr == nullptr) {
                state.active_voice_handles[i] = state.active_voice_handles.back();
                state.active_voice_handles.pop_back();
                continue;
            }
            const auto& voice = *(*ptr);
            if (voice.initialized_sound && !voice.looping && !voice.paused &&
                ma_sound_at_end(&voice.sound) == MA_TRUE) {
                destroyVoiceAt(state, i);
                continue;
            }
            ++i;
        }
    }

    void applyMasterGain(AudioEngineState& state) noexcept {
        if (state.engine_initialized) {
            const auto gain = state.muted ? 0.0f : state.master_volume;
            ma_engine_set_volume(&state.engine, gain);
        }
    }
}

namespace aru::audio {
    aru::base::Result<AudioEngineHandle> createAudioEngine(const AudioEngineDesc& desc) {
        auto* state          = new (std::nothrow) AudioEngineState{};
        if (state == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfMemory, "Failed to allocate AudioEngineState.");
        }

        state->sample_rate   = std::clamp(desc.sample_rate, uint32_t{8000u}, uint32_t{192000u});
        state->channels      = std::clamp(desc.channels, uint32_t{1u}, uint32_t{8u});
        state->max_voices    = std::clamp(desc.max_voices, uint32_t{1u}, uint32_t{256u});
        state->master_volume = sanitizeVolume(desc.master_volume);

        auto try_init = [&](bool null_mode) -> ma_result {
            auto cfg       = ma_engine_config_init();
            cfg.channels   = state->channels;
            cfg.sampleRate = state->sample_rate;
            if (null_mode) {
                cfg.noDevice = MA_TRUE;
            }
            return ma_engine_init(&cfg, &state->engine);
        };

        auto init_result = MA_ERROR;
        if (desc.backend == AudioBackendMode::Null) {
            init_result            = try_init(true);
            state->is_null_backend = true;
        }
        else {
            init_result = try_init(false);
            if (init_result != MA_SUCCESS) {
                aru::base::logWarn("Audio", "Default audio device init failed (code={}); falling back to Null backend.", static_cast<int>(init_result));
                init_result            = try_init(true);
                state->is_null_backend = true;
            }
        }

        if (init_result != MA_SUCCESS) {
            delete state;
            return aru::base::makeUnexpected(aru::base::ErrorCode::PlatformFailure, "Failed to initialize miniaudio engine.");
        }

        state->engine_initialized = true;
        applyMasterGain(*state);

        auto handle          = AudioEngineHandle{new (std::nothrow) AudioEngine{}};
        if (!handle) {
            ma_engine_uninit(&state->engine);
            delete state;
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfMemory, "Failed to allocate AudioEngine handle.");
        }
        handle->native_state = state;
        return handle;
    }

    AudioEngine::~AudioEngine() noexcept {
        stopAll();
        if (auto* state = asState(native_state)) {
            state->clips.clear();
            if (state->engine_initialized) {
                ma_engine_uninit(&state->engine);
                state->engine_initialized = false;
            }
            delete state;
            native_state = nullptr;
        }
    }

    aru::base::Result<AudioClipHandle> AudioEngine::loadClipFile(std::string_view file_path, bool stream) {
        auto* state = asState(native_state);
        if (state == nullptr || !state->engine_initialized) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "AudioEngine is not initialized.");
        }
        if (file_path.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Audio clip path is empty.");
        }

        const auto path_str = std::string{file_path};
        auto       ec       = std::error_code{};
        if (!std::filesystem::exists(std::filesystem::path{path_str}, ec) || ec) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotFound, "Audio clip file does not exist.");
        }

        // Probe file decode upfront so corrupt/unsupported assets fail immediately.
        auto probe_decoder = ma_decoder{};
        const auto probe_res = ma_decoder_init_file(path_str.c_str(), nullptr, &probe_decoder);
        if (probe_res != MA_SUCCESS) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Audio clip file could not be decoded.");
        }
        const auto out_rate     = probe_decoder.outputSampleRate;
        const auto out_channels = probe_decoder.outputChannels;
        ma_decoder_uninit(&probe_decoder);

        const auto handle = state->clips.emplace(ClipRecord{
            .is_pcm      = false,
            .stream      = stream,
            .file_path   = path_str,
            .pcm_samples = {},
            .sample_rate = (out_rate > 0u) ? out_rate : state->sample_rate,
            .channels    = (out_channels > 0u) ? out_channels : state->channels
        });
        return handle;
    }

    aru::base::Result<AudioClipHandle> AudioEngine::createPcmClip(const PcmClipDesc& desc) {
        auto* state = asState(native_state);
        if (state == nullptr || !state->engine_initialized) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "AudioEngine is not initialized.");
        }
        if (desc.interleaved_samples.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "PCM clip samples are empty.");
        }
        if (desc.sample_rate < 8000u || desc.sample_rate > 192000u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "PCM clip sample rate must be in [8000, 192000].");
        }
        if (desc.channels < 1u || desc.channels > 8u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "PCM clip channels must be in [1, 8].");
        }
        if ((desc.interleaved_samples.size() % static_cast<size_t>(desc.channels)) != 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "PCM sample count must be a multiple of channel count.");
        }

        auto samples = std::vector<float>{desc.interleaved_samples.begin(), desc.interleaved_samples.end()};
        const auto handle = state->clips.emplace(ClipRecord{
            .is_pcm      = true,
            .stream      = false,
            .file_path   = {},
            .pcm_samples = std::move(samples),
            .sample_rate = desc.sample_rate,
            .channels    = desc.channels
        });
        return handle;
    }

    bool AudioEngine::isClipAlive(AudioClipHandle clip) const noexcept {
        const auto* state = asState(native_state);
        return state != nullptr && state->clips.isAlive(clip);
    }

    bool AudioEngine::destroyClip(AudioClipHandle clip) noexcept {
        auto* state = asState(native_state);
        if (state == nullptr || !state->clips.isAlive(clip)) {
            return false;
        }

        // Stop and release every active voice referencing this clip before freeing its backing data.
        auto i = size_t{0u};
        while (i < state->active_voice_handles.size()) {
            const auto vh  = state->active_voice_handles[i];
            const auto* vp = state->voices.get(vh);
            if (vp != nullptr && *vp != nullptr && (*vp)->source_clip == clip) {
                destroyVoiceAt(*state, i);
                continue;
            }
            ++i;
        }
        return state->clips.destroy(clip);
    }

    aru::base::Result<AudioVoiceHandle> AudioEngine::play(AudioClipHandle clip, const AudioPlayDesc& desc) {
        auto* state = asState(native_state);
        if (state == nullptr || !state->engine_initialized) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "AudioEngine is not initialized.");
        }
        const auto* clip_rec = state->clips.get(clip);
        if (clip_rec == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Audio clip handle is invalid or expired.");
        }

        reclaimFinishedVoices(*state);

        if (state->active_voice_handles.size() >= state->max_voices) {
            // Steal the oldest non-looping voice if available.
            auto steal_idx   = state->active_voice_handles.size();
            auto oldest_seq  = uint64_t{UINT64_MAX};
            for (auto i = size_t{0u}; i < state->active_voice_handles.size(); ++i) {
                const auto* vp = state->voices.get(state->active_voice_handles[i]);
                if (vp != nullptr && *vp != nullptr && !(*vp)->looping && (*vp)->spawn_order < oldest_seq) {
                    oldest_seq = (*vp)->spawn_order;
                    steal_idx  = i;
                }
            }
            if (steal_idx == state->active_voice_handles.size()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "AudioEngine max voice limit reached (all looping).");
            }
            destroyVoiceAt(*state, steal_idx);
        }

        auto voice         = std::make_unique<VoiceData>();
        voice->source_clip = clip;
        voice->looping     = desc.loop;
        voice->spawn_order = state->next_spawn_order++;

        if (clip_rec->is_pcm) {
            voice->uses_pcm_buffer = true;
            const auto frame_count = static_cast<ma_uint64>(clip_rec->pcm_samples.size() / static_cast<size_t>(clip_rec->channels));
            auto       buf_cfg     = ma_audio_buffer_config_init(
                ma_format_f32,
                clip_rec->channels,
                frame_count,
                clip_rec->pcm_samples.data(),
                nullptr
            );
            buf_cfg.sampleRate = clip_rec->sample_rate;
            if (ma_audio_buffer_init(&buf_cfg, &voice->pcm_buffer) != MA_SUCCESS) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::PlatformFailure, "Failed to initialize audio PCM buffer.");
            }
            voice->initialized_buffer = true;

            if (ma_sound_init_from_data_source(&state->engine, &voice->pcm_buffer, 0u, nullptr, &voice->sound) != MA_SUCCESS) {
                voice->uninit();
                return aru::base::makeUnexpected(aru::base::ErrorCode::PlatformFailure, "Failed to initialize sound from PCM buffer.");
            }
            voice->initialized_sound = true;
        }
        else {
            const auto flags = clip_rec->stream ? static_cast<ma_uint32>(MA_SOUND_FLAG_STREAM) : static_cast<ma_uint32>(MA_SOUND_FLAG_DECODE);
            if (ma_sound_init_from_file(&state->engine, clip_rec->file_path.c_str(), flags, nullptr, nullptr, &voice->sound) != MA_SUCCESS) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::PlatformFailure, "Failed to initialize sound from file.");
            }
            voice->initialized_sound = true;
        }

        ma_sound_set_volume(&voice->sound, sanitizeVolume(desc.volume));
        ma_sound_set_pitch(&voice->sound, sanitizePitch(desc.pitch));
        ma_sound_set_pan(&voice->sound, sanitizePan(desc.pan));
        ma_sound_set_looping(&voice->sound, desc.loop ? MA_TRUE : MA_FALSE);
        ma_sound_set_spatialization_enabled(&voice->sound, desc.spatial ? MA_TRUE : MA_FALSE);
        if (desc.spatial) {
            const auto min_d = (std::isfinite(desc.min_distance) && desc.min_distance >= 0.01f) ? desc.min_distance : 0.01f;
            const auto max_d = (std::isfinite(desc.max_distance) && desc.max_distance > min_d) ? desc.max_distance : (min_d + 1.0f);
            const auto roll  = (std::isfinite(desc.rolloff) && desc.rolloff >= 0.0f) ? desc.rolloff : 1.0f;
            ma_sound_set_position(&voice->sound, desc.position.x, desc.position.y, desc.position.z);
            ma_sound_set_min_distance(&voice->sound, min_d);
            ma_sound_set_max_distance(&voice->sound, max_d);
            ma_sound_set_rolloff(&voice->sound, roll);
            ma_sound_set_attenuation_model(&voice->sound, toMaAttenuation(desc.attenuation));
        }

        if (ma_sound_start(&voice->sound) != MA_SUCCESS) {
            voice->uninit();
            return aru::base::makeUnexpected(aru::base::ErrorCode::PlatformFailure, "Failed to start audio voice.");
        }

        const auto handle = state->voices.emplace(std::move(voice));
        state->active_voice_handles.push_back(handle);
        return handle;
    }

    bool AudioEngine::isVoicePlaying(AudioVoiceHandle voice) const noexcept {
        const auto* state = asState(native_state);
        if (state == nullptr) {
            return false;
        }
        const auto* ptr = state->voices.get(voice);
        if (ptr == nullptr || *ptr == nullptr || !(*ptr)->initialized_sound) {
            return false;
        }
        return !(*ptr)->paused && (ma_sound_is_playing(&(*ptr)->sound) == MA_TRUE);
    }

    bool AudioEngine::setVoiceVolume(AudioVoiceHandle voice, float volume) noexcept {
        auto* state = asState(native_state);
        if (state == nullptr) {
            return false;
        }
        auto* ptr = state->voices.get(voice);
        if (ptr == nullptr || *ptr == nullptr || !(*ptr)->initialized_sound) {
            return false;
        }
        ma_sound_set_volume(&(*ptr)->sound, sanitizeVolume(volume));
        return true;
    }

    bool AudioEngine::setVoicePitch(AudioVoiceHandle voice, float pitch) noexcept {
        auto* state = asState(native_state);
        if (state == nullptr) {
            return false;
        }
        auto* ptr = state->voices.get(voice);
        if (ptr == nullptr || *ptr == nullptr || !(*ptr)->initialized_sound) {
            return false;
        }
        ma_sound_set_pitch(&(*ptr)->sound, sanitizePitch(pitch));
        return true;
    }

    bool AudioEngine::setVoicePan(AudioVoiceHandle voice, float pan) noexcept {
        auto* state = asState(native_state);
        if (state == nullptr) {
            return false;
        }
        auto* ptr = state->voices.get(voice);
        if (ptr == nullptr || *ptr == nullptr || !(*ptr)->initialized_sound) {
            return false;
        }
        ma_sound_set_pan(&(*ptr)->sound, sanitizePan(pan));
        return true;
    }

    bool AudioEngine::setVoicePosition(AudioVoiceHandle voice, const aru::math::Vec3& position) noexcept {
        auto* state = asState(native_state);
        if (state == nullptr) {
            return false;
        }
        auto* ptr = state->voices.get(voice);
        if (ptr == nullptr || *ptr == nullptr || !(*ptr)->initialized_sound) {
            return false;
        }
        ma_sound_set_spatialization_enabled(&(*ptr)->sound, MA_TRUE);
        ma_sound_set_position(&(*ptr)->sound, position.x, position.y, position.z);
        return true;
    }

    bool AudioEngine::setVoicePosition2D(AudioVoiceHandle voice, const aru::math::Vec2& position) noexcept {
        return setVoicePosition(voice, {position.x, position.y, 0.0f});
    }

    bool AudioEngine::setVoiceLooping(AudioVoiceHandle voice, bool loop) noexcept {
        auto* state = asState(native_state);
        if (state == nullptr) {
            return false;
        }
        auto* ptr = state->voices.get(voice);
        if (ptr == nullptr || *ptr == nullptr || !(*ptr)->initialized_sound) {
            return false;
        }
        (*ptr)->looping = loop;
        ma_sound_set_looping(&(*ptr)->sound, loop ? MA_TRUE : MA_FALSE);
        return true;
    }

    bool AudioEngine::pauseVoice(AudioVoiceHandle voice) noexcept {
        auto* state = asState(native_state);
        if (state == nullptr) {
            return false;
        }
        auto* ptr = state->voices.get(voice);
        if (ptr == nullptr || *ptr == nullptr || !(*ptr)->initialized_sound) {
            return false;
        }
        (*ptr)->paused = true;
        ma_sound_stop(&(*ptr)->sound);
        return true;
    }

    bool AudioEngine::resumeVoice(AudioVoiceHandle voice) noexcept {
        auto* state = asState(native_state);
        if (state == nullptr) {
            return false;
        }
        auto* ptr = state->voices.get(voice);
        if (ptr == nullptr || *ptr == nullptr || !(*ptr)->initialized_sound) {
            return false;
        }
        (*ptr)->paused = false;
        return ma_sound_start(&(*ptr)->sound) == MA_SUCCESS;
    }

    bool AudioEngine::stopVoice(AudioVoiceHandle voice) noexcept {
        auto* state = asState(native_state);
        if (state == nullptr) {
            return false;
        }
        for (auto i = size_t{0u}; i < state->active_voice_handles.size(); ++i) {
            if (state->active_voice_handles[i] == voice) {
                destroyVoiceAt(*state, i);
                return true;
            }
        }
        return false;
    }

    void AudioEngine::stopAll() noexcept {
        auto* state = asState(native_state);
        if (state == nullptr) {
            return;
        }
        while (!state->active_voice_handles.empty()) {
            destroyVoiceAt(*state, state->active_voice_handles.size() - 1u);
        }
        state->voices.clear();
    }

    void AudioEngine::setListener(const AudioListenerDesc& listener) noexcept {
        auto* state = asState(native_state);
        if (state == nullptr || !state->engine_initialized) {
            return;
        }
        ma_engine_listener_set_position(&state->engine, 0u, listener.position.x, listener.position.y, listener.position.z);
        ma_engine_listener_set_direction(&state->engine, 0u, listener.forward.x, listener.forward.y, listener.forward.z);
        ma_engine_listener_set_world_up(&state->engine, 0u, listener.up.x, listener.up.y, listener.up.z);
        ma_engine_listener_set_velocity(&state->engine, 0u, listener.velocity.x, listener.velocity.y, listener.velocity.z);
    }

    void AudioEngine::setListener2D(const aru::math::Vec2& position, float z_height) noexcept {
        setListener(AudioListenerDesc{
            .position = {position.x, position.y, z_height},
            .forward  = {0.0f, 0.0f, -1.0f},
            .up       = {0.0f, 1.0f, 0.0f},
            .velocity = {0.0f, 0.0f, 0.0f}
        });
    }

    void AudioEngine::setMasterVolume(float volume) noexcept {
        auto* state = asState(native_state);
        if (state == nullptr) {
            return;
        }
        state->master_volume = sanitizeVolume(volume);
        applyMasterGain(*state);
    }

    float AudioEngine::masterVolume() const noexcept {
        const auto* state = asState(native_state);
        return (state != nullptr) ? state->master_volume : 0.0f;
    }

    void AudioEngine::setMuted(bool muted) noexcept {
        auto* state = asState(native_state);
        if (state == nullptr) {
            return;
        }
        state->muted = muted;
        applyMasterGain(*state);
    }

    bool AudioEngine::isMuted() const noexcept {
        const auto* state = asState(native_state);
        return state != nullptr && state->muted;
    }

    void AudioEngine::update() noexcept {
        auto* state = asState(native_state);
        if (state == nullptr || !state->engine_initialized) {
            return;
        }
        reclaimFinishedVoices(*state);
    }

    AudioStats AudioEngine::stats() const noexcept {
        const auto* state = asState(native_state);
        if (state == nullptr) {
            return AudioStats{};
        }
        return AudioStats{
            .sample_rate        = state->sample_rate,
            .channels           = state->channels,
            .clip_count         = state->clips.size(),
            .active_voice_count = state->active_voice_handles.size(),
            .is_null_backend    = state->is_null_backend,
            .muted              = state->muted
        };
    }
}
