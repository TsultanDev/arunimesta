module;
#include <string>
#include <string_view>

export module aru.engine:Serializer;

import aru.core;
import :Scene;

export namespace aru::engine {
    [[nodiscard]] std::string               serializeSceneToArucsn(const Scene& scene, std::string_view sceneName = "Untitled");
    [[nodiscard]] aru::base::Result<void>   deserializeSceneFromArucsn(std::string_view text, Scene& outScene, std::string* outSceneName = nullptr);
    [[nodiscard]] aru::base::Result<void>   saveSceneFile(const Scene& scene, std::string_view filePath, std::string_view sceneName = "Untitled");
    [[nodiscard]] aru::base::Result<void>   loadSceneFile(std::string_view filePath, Scene& outScene, std::string* outSceneName = nullptr);
}