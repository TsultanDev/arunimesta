# Referensi API Audio — `aru.core:audio.*`

Dokumen ini adalah referensi API resmi untuk subsistem audio **`aru.core:audio.*`** (namespace **`aru::audio`**, target CMake **`aru_core`**). Backend **miniaudio `0.11.26`** diisolasi sepenuhnya di [engine/sources/core/audio/](../../engine/sources/core/audio/) (`miniaudio_impl.cpp` dengan `-w`) sehingga tidak ada satu pun simbol `ma_*` atau header backend yang bocor ke file `.cppm`.

## 1. Pemetaan File

| Partisi | Interface (`.cppm`) | Implementasi (`.cpp`) | Isi Utama |
| :--- | :--- | :--- | :--- |
| `aru.core:audio.Types` | [types.cppm](../../engine/modules/core/audio/types.cppm) | — (*interface-only*) | `AudioClipHandle`, `AudioVoiceHandle`, `AudioBackendMode`, `AttenuationModel`, `AudioEngineDesc`, `PcmClipDesc`, `AudioPlayDesc`, `AudioListenerDesc`, `AudioStats` |
| `aru.core:audio.Engine` | [engine.cppm](../../engine/modules/core/audio/engine.cppm) | [audio_miniaudio.cpp](../../engine/sources/core/audio/audio_miniaudio.cpp), [miniaudio_impl.cpp](../../engine/sources/core/audio/miniaudio_impl.cpp) | *Single pinned class* `AudioEngine`, `AudioEngineHandle`, `createAudioEngine()` |

## 2. Tipe & Deskriptor (`aru.core:audio.Types`)

- **`AudioClipHandle` / `AudioVoiceHandle`:** `GenerationalHandle<Tag>` yang aman terhadap *stale handle*.
- **`AudioBackendMode`:** `Auto` (default; perangkat OS seperti WASAPI dengan fallback otomatis ke `Null` bila gagal) dan `Null` (*headless* untuk unit test dan `--smoke`).
- **`AttenuationModel`:** `None`, `Inverse`, `Linear`, `Exponential`.
- **`AudioPlayDesc`:** `volume`, `pitch` (`[0.1, 4.0]`), `pan` (`[-1, 1]`), `loop`, `spatial`, `position`, `min_distance`, `max_distance`, `rolloff`, `attenuation`.
- **`AudioListenerDesc`:** `position`, `forward`, `up`, `velocity`.

## 3. `AudioEngine` (`aru.core:audio.Engine`)

```cpp
[[nodiscard]] aru::base::Result<AudioEngineHandle> createAudioEngine(const AudioEngineDesc& desc = {});
```

- **Aset Klip:** `loadClipFile(path, stream)` (mendukung **WAV/MP3/FLAC** dengan probe dekoding upfront), `createPcmClip(desc)` (float32 *interleaved*), `isClipAlive()`, `destroyClip()` (otomatis menghentikan voice terkait terlebih dahulu).
- **Playback Polyphonic:** `play(clip, desc)` (mendukung *reclaim* voice selesai & *voice stealing* voice non-looping tertua saat `max_voices` penuh), `isVoicePlaying()`, `setVoiceVolume()`, `setVoicePitch()`, `setVoicePan()`, `setVoicePosition()`, `setVoicePosition2D()`, `setVoiceLooping()`, `pauseVoice()`, `resumeVoice()`, `stopVoice()`, `stopAll()`.
- **Listener & Master:** `setListener()`, `setListener2D()`, `setMasterVolume()`, `masterVolume()`, `setMuted()`, `isMuted()`, `update()`, `stats()`.

## 4. Verifikasi

Unit test [tests/core_audio_tests.cpp](../../tests/core_audio_tests.cpp) (`aru_core_audio_tests`, **3 test**):
1. `audio.AudioEngine Null backend lifecycle and PinnedObject`
2. `audio.PCM clip creation, polyphonic playback, voice control, and spatial 2D/3D`
3. `audio.MP3 streaming playback, voice limit stealing, and stale handle safety`
