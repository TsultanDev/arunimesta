module;
#include <string_view>

module aru.engine;

import aru.core;
import :Components;

namespace aru::engine {
    std::string_view spritePlaybackModeName(SpritePlaybackMode mode) noexcept {
        switch (mode) {
            case SpritePlaybackMode::Loop:
                return "Loop";
            case SpritePlaybackMode::Once:
                return "Once";
            case SpritePlaybackMode::PingPong:
                return "PingPong";
            default:
                return "Loop";
        }
    }

    bool tryParseSpritePlaybackMode(std::string_view name, SpritePlaybackMode& out_mode) noexcept {
        if (name == "Loop") {
            out_mode = SpritePlaybackMode::Loop;
            return true;
        }
        if (name == "Once") {
            out_mode = SpritePlaybackMode::Once;
            return true;
        }
        if (name == "PingPong") {
            out_mode = SpritePlaybackMode::PingPong;
            return true;
        }
        return false;
    }

    std::string_view particleShapeKindName(ParticleShapeKind shape) noexcept {
        switch (shape) {
            case ParticleShapeKind::SoftCircle:
                return "SoftCircle";
            case ParticleShapeKind::Spark:
                return "Spark";
            case ParticleShapeKind::Quad:
                return "Quad";
            default:
                return "SoftCircle";
        }
    }

    bool tryParseParticleShapeKind(std::string_view name, ParticleShapeKind& out_shape) noexcept {
        if (name == "SoftCircle") {
            out_shape = ParticleShapeKind::SoftCircle;
            return true;
        }
        if (name == "Spark") {
            out_shape = ParticleShapeKind::Spark;
            return true;
        }
        if (name == "Quad") {
            out_shape = ParticleShapeKind::Quad;
            return true;
        }
        return false;
    }

    std::string_view audioAttenuationName(aru::audio::AttenuationModel model) noexcept {
        switch (model) {
            case aru::audio::AttenuationModel::None:
                return "None";
            case aru::audio::AttenuationModel::Inverse:
                return "Inverse";
            case aru::audio::AttenuationModel::Linear:
                return "Linear";
            case aru::audio::AttenuationModel::Exponential:
                return "Exponential";
            default:
                return "Inverse";
        }
    }

    bool tryParseAudioAttenuation(std::string_view name, aru::audio::AttenuationModel& out_model) noexcept {
        if (name == "None") {
            out_model = aru::audio::AttenuationModel::None;
            return true;
        }
        if (name == "Inverse") {
            out_model = aru::audio::AttenuationModel::Inverse;
            return true;
        }
        if (name == "Linear") {
            out_model = aru::audio::AttenuationModel::Linear;
            return true;
        }
        if (name == "Exponential") {
            out_model = aru::audio::AttenuationModel::Exponential;
            return true;
        }
        return false;
    }

    std::string_view cameraRigModeName(CameraRigMode mode) noexcept {
        switch (mode) {
            case CameraRigMode::Follow3D:
                return "Follow3D";
            case CameraRigMode::Orbit3D:
                return "Orbit3D";
            case CameraRigMode::Follow2D:
                return "Follow2D";
            default:
                return "Follow3D";
        }
    }

    bool tryParseCameraRigMode(std::string_view name, CameraRigMode& out_mode) noexcept {
        if (name == "Follow3D") {
            out_mode = CameraRigMode::Follow3D;
            return true;
        }
        if (name == "Orbit3D") {
            out_mode = CameraRigMode::Orbit3D;
            return true;
        }
        if (name == "Follow2D") {
            out_mode = CameraRigMode::Follow2D;
            return true;
        }
        return false;
    }
}
