#include "test_harness.hpp"

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

import aru;

namespace {
    namespace audio = aru::audio;
    namespace base  = aru::base;

    [[nodiscard]] std::vector<float> makeSinePcm(float freq_hz, float duration_sec, uint32_t sample_rate = 48000u) {
        const auto frames = static_cast<size_t>(static_cast<float>(sample_rate) * duration_sec);
        auto       pcm    = std::vector<float>(frames);
        constexpr auto two_pi = 6.283185307f;
        for (auto i = size_t{0u}; i < frames; ++i) {
            const auto t = static_cast<float>(i) / static_cast<float>(sample_rate);
            pcm[i]       = 0.25f * std::sin(two_pi * freq_hz * t);
        }
        return pcm;
    }

    [[nodiscard]] std::string findTestMp3Path() {
#if defined(ARU_ASSETS_DIR)
        const auto p = std::string{ARU_ASSETS_DIR} + "/T-KT.mp3";
        if (std::filesystem::exists(p)) {
            return p;
        }
#endif
        if (std::filesystem::exists("assets/T-KT.mp3")) {
            return "assets/T-KT.mp3";
        }
        return {};
    }
}

ARU_TEST("audio.AudioEngine Null backend lifecycle and PinnedObject") {
    static_assert(base::PinnedObject<audio::AudioEngine>);

    auto eng_res = audio::createAudioEngine(audio::AudioEngineDesc{
        .backend       = audio::AudioBackendMode::Null,
        .sample_rate   = 48000u,
        .channels      = 2u,
        .max_voices    = 8u,
        .master_volume = 0.8f
    });
    ARU_EXPECT(eng_res.has_value());
    if (!eng_res.has_value()) {
        return;
    }

    auto& eng = *(*eng_res);
    const auto st = eng.stats();
    ARU_EXPECT(st.is_null_backend);
    ARU_EXPECT_EQ(st.sample_rate, uint32_t{48000u});
    ARU_EXPECT_EQ(st.channels, uint32_t{2u});
    ARU_EXPECT_EQ(st.clip_count, size_t{0u});
    ARU_EXPECT_EQ(st.active_voice_count, size_t{0u});

    eng.setMasterVolume(-5.0f);
    ARU_EXPECT(std::fabs(eng.masterVolume()) < 1.0e-5f);
    eng.setMasterVolume(0.65f);
    ARU_EXPECT(std::fabs(eng.masterVolume() - 0.65f) < 1.0e-5f);
    eng.setMuted(true);
    ARU_EXPECT(eng.isMuted());
    ARU_EXPECT(eng.stats().muted);
    eng.setMuted(false);
    ARU_EXPECT(!eng.isMuted());
}

ARU_TEST("audio.PCM clip creation, polyphonic playback, voice control, and spatial 2D/3D") {
    auto eng_res = audio::createAudioEngine(audio::AudioEngineDesc{
        .backend    = audio::AudioBackendMode::Null,
        .max_voices = 8u
    });
    ARU_EXPECT(eng_res.has_value());
    if (!eng_res.has_value()) {
        return;
    }
    auto& eng = *(*eng_res);

    // Invalid PCM rejected.
    ARU_EXPECT(!eng.createPcmClip(audio::PcmClipDesc{}).has_value());
    const auto odd = std::vector<float>{0.1f, 0.2f, 0.3f};
    ARU_EXPECT(!eng.createPcmClip(audio::PcmClipDesc{.interleaved_samples = odd, .sample_rate = 48000u, .channels = 2u}).has_value());

    const auto pcm      = makeSinePcm(440.0f, 1.0f);
    const auto clip_res = eng.createPcmClip(audio::PcmClipDesc{.interleaved_samples = pcm, .sample_rate = 48000u, .channels = 1u});
    ARU_EXPECT(clip_res.has_value());
    if (!clip_res.has_value()) {
        return;
    }
    const auto clip = *clip_res;
    ARU_EXPECT(eng.isClipAlive(clip));

    eng.setListener(audio::AudioListenerDesc{.position = {0.0f, 1.0f, 0.0f}, .forward = {0.0f, 0.0f, -1.0f}, .up = {0.0f, 1.0f, 0.0f}});
    eng.setListener2D({1.0f, 2.0f}, 3.0f);

    const auto v1_res = eng.play(clip, audio::AudioPlayDesc{.volume = 0.7f, .pitch = 1.25f, .pan = -0.5f, .loop = true, .spatial = true, .position = {2.0f, 0.0f, -3.0f}});
    const auto v2_res = eng.play(clip, audio::AudioPlayDesc{.volume = 0.5f, .loop = false, .spatial = false});
    ARU_EXPECT(v1_res.has_value() && v2_res.has_value());
    if (!v1_res.has_value() || !v2_res.has_value()) {
        return;
    }

    const auto v1 = *v1_res;
    const auto v2 = *v2_res;
    ARU_EXPECT_EQ(eng.stats().active_voice_count, size_t{2u});
    ARU_EXPECT(eng.isVoicePlaying(v1) && eng.isVoicePlaying(v2));

    ARU_EXPECT(eng.setVoiceVolume(v1, 0.4f));
    ARU_EXPECT(eng.setVoicePitch(v1, 1.5f));
    ARU_EXPECT(eng.setVoicePan(v1, 0.25f));
    ARU_EXPECT(eng.setVoicePosition(v1, {5.0f, 1.0f, -2.0f}));
    ARU_EXPECT(eng.setVoicePosition2D(v1, {2.0f, 4.0f}));
    ARU_EXPECT(eng.setVoiceLooping(v1, true));
    ARU_EXPECT(eng.pauseVoice(v1));
    ARU_EXPECT(!eng.isVoicePlaying(v1));
    ARU_EXPECT(eng.resumeVoice(v1));
    ARU_EXPECT(eng.isVoicePlaying(v1));

    ARU_EXPECT(eng.stopVoice(v2));
    ARU_EXPECT(!eng.stopVoice(v2));
    ARU_EXPECT_EQ(eng.stats().active_voice_count, size_t{1u});

    // Destroying clip stops & releases all referencing voices cleanly.
    ARU_EXPECT(eng.destroyClip(clip));
    ARU_EXPECT(!eng.isClipAlive(clip));
    ARU_EXPECT(!eng.isVoicePlaying(v1));
    ARU_EXPECT_EQ(eng.stats().active_voice_count, size_t{0u});
}

ARU_TEST("audio.MP3 streaming playback, voice limit stealing, and stale handle safety") {
    auto eng_res = audio::createAudioEngine(audio::AudioEngineDesc{
        .backend    = audio::AudioBackendMode::Null,
        .max_voices = 3u
    });
    ARU_EXPECT(eng_res.has_value());
    if (!eng_res.has_value()) {
        return;
    }
    auto& eng = *(*eng_res);

    // Missing file fails cleanly.
    ARU_EXPECT(!eng.loadClipFile("assets/does_not_exist_12345.mp3", true).has_value());

    const auto mp3_path = findTestMp3Path();
    ARU_EXPECT(!mp3_path.empty());
    if (!mp3_path.empty()) {
        const auto bgm_res = eng.loadClipFile(mp3_path, true);
        ARU_EXPECT(bgm_res.has_value());
        if (bgm_res.has_value()) {
            const auto bgm_v = eng.play(*bgm_res, audio::AudioPlayDesc{.volume = 0.5f, .loop = true, .spatial = false});
            ARU_EXPECT(bgm_v.has_value() && eng.isVoicePlaying(*bgm_v));
            ARU_EXPECT(eng.pauseVoice(*bgm_v));
            ARU_EXPECT(!eng.isVoicePlaying(*bgm_v));
            ARU_EXPECT(eng.resumeVoice(*bgm_v));
            ARU_EXPECT(eng.isVoicePlaying(*bgm_v));
            eng.stopAll();
            ARU_EXPECT_EQ(eng.stats().active_voice_count, size_t{0u});
            ARU_EXPECT(eng.destroyClip(*bgm_res));
        }
    }

    // Voice limit stealing for non-looping voices.
    const auto pcm  = makeSinePcm(330.0f, 1.0f);
    const auto clip = eng.createPcmClip(audio::PcmClipDesc{.interleaved_samples = pcm, .sample_rate = 48000u, .channels = 1u});
    ARU_EXPECT(clip.has_value());
    if (!clip.has_value()) {
        return;
    }
    const auto a = eng.play(*clip, audio::AudioPlayDesc{.loop = false});
    const auto b = eng.play(*clip, audio::AudioPlayDesc{.loop = false});
    const auto c = eng.play(*clip, audio::AudioPlayDesc{.loop = false});
    const auto d = eng.play(*clip, audio::AudioPlayDesc{.loop = false});
    ARU_EXPECT(a.has_value() && b.has_value() && c.has_value() && d.has_value());
    ARU_EXPECT_EQ(eng.stats().active_voice_count, size_t{3u});
    // Oldest voice (a) was stolen.
    ARU_EXPECT(!eng.isVoicePlaying(*a));

    // All-looping overflow returns OutOfRange.
    eng.stopAll();
    ARU_EXPECT(eng.play(*clip, audio::AudioPlayDesc{.loop = true}).has_value());
    ARU_EXPECT(eng.play(*clip, audio::AudioPlayDesc{.loop = true}).has_value());
    ARU_EXPECT(eng.play(*clip, audio::AudioPlayDesc{.loop = true}).has_value());
    const auto overflow = eng.play(*clip, audio::AudioPlayDesc{.loop = true});
    ARU_EXPECT(!overflow.has_value() && overflow.error().code == base::ErrorCode::OutOfRange);

    eng.stopAll();
    ARU_EXPECT(eng.destroyClip(*clip));
    // Stale clip handle rejected.
    ARU_EXPECT(!eng.play(*clip).has_value());
}

int main() {
    return aru::test::runAllTests();
}
