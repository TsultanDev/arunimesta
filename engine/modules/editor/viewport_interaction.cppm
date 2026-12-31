module;
#include <cstdint>

export module aru.editor:ViewportInteraction;

import aru.core;
import aru.renderer;
import aru.engine;

export namespace aru::editor {
    enum class GizmoAxis : uint32_t {
        None = 0,
        X    = 1,
        Y    = 2,
        Z    = 3
    };

    [[nodiscard]] aru::math::Vec3        gizmoAxisDirection(GizmoAxis axis) noexcept;
    [[nodiscard]] aru::engine::EntityId  pickEntity3D(
        const aru::engine::Scene&      scene,
        const aru::render3d::Camera3D& camera,
        aru::math::Vec2                localMousePos
    ) noexcept;
    [[nodiscard]] aru::engine::EntityId  pickEntity2D(
        const aru::engine::Scene&      scene,
        const aru::render2d::Camera2D& camera,
        aru::math::Vec2                localMousePos
    ) noexcept;
    [[nodiscard]] GizmoAxis              hitTestGizmoAxis(
        const aru::render3d::Camera3D& camera,
        const aru::math::Vec3&         gizmoOrigin,
        aru::math::Vec2                localMousePos,
        float                          worldScaleFactor = 0.16f
    ) noexcept;
    [[nodiscard]] float                  projectRayOntoAxis(
        const aru::render3d::Ray3D& ray,
        const aru::math::Vec3&      axisOrigin,
        const aru::math::Vec3&      axisDir
    ) noexcept;
}
