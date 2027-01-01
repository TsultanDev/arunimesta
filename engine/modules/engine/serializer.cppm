module;
#include <string>
#include <string_view>

export module aru.engine:Serializer;

import aru.core;
import :Scene;

export namespace aru::engine {
    [[nodiscard]] std::string             serializeSceneToArucsn(const Scene& scene, std::string_view scene_name = "Untitled");
    [[nodiscard]] aru::base::Result<void> deserializeSceneFromArucsn(std::string_view text, Scene& out_scene, std::string* out_scene_name = nullptr);
    [[nodiscard]] aru::base::Result<void> saveSceneFile(const Scene& scene, std::string_view file_path, std::string_view scene_name = "Untitled");
    [[nodiscard]] aru::base::Result<void> loadSceneFile(std::string_view file_path, Scene& out_scene, std::string* out_scene_name = nullptr);
}
