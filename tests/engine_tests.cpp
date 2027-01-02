#include "test_harness.hpp"

#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

import aru;

namespace {
    namespace base   = aru::base;
    namespace math   = aru::math;
    namespace engine = aru::engine;

    [[nodiscard]] bool approxEq(float a, float b, float eps = 1e-4f) noexcept {
        return std::fabs(a - b) <= eps;
    }

    [[nodiscard]] bool vec3ApproxEq(const math::Vec3& a, const math::Vec3& b, float eps = 1e-4f) noexcept {
        return approxEq(a.x, b.x, eps) && approxEq(a.y, b.y, eps) && approxEq(a.z, b.z, eps);
    }

    [[nodiscard]] bool vec4ApproxEq(const math::Vec4& a, const math::Vec4& b, float eps = 1e-4f) noexcept {
        return approxEq(a.x, b.x, eps) && approxEq(a.y, b.y, eps) && approxEq(a.z, b.z, eps) && approxEq(a.w, b.w, eps);
    }

    [[nodiscard]] bool vec2ApproxEq(const math::Vec2& a, const math::Vec2& b, float eps = 1e-4f) noexcept {
        return approxEq(a.x, b.x, eps) && approxEq(a.y, b.y, eps);
    }

    [[nodiscard]] std::string makeTempFilePath(std::string_view tag, std::string_view ext) {
        const char* tempEnv = std::getenv("TEMP");
        if (tempEnv == nullptr || tempEnv[0] == '\0') {
            tempEnv = std::getenv("TMP");
        }
        if (tempEnv == nullptr || tempEnv[0] == '\0') {
            return {};
        }

        const auto     stamp = static_cast<uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
        const uint64_t salt  = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(&stamp));
        std::string    path{tempEnv};
        if (path.back() != '\\' && path.back() != '/') {
            path.push_back('\\');
        }
        path.append("aru_qa_");
        path.append(tag);
        path.push_back('_');
        path.append(std::to_string(stamp));
        path.push_back('_');
        path.append(std::to_string(salt));
        path.append(ext);
        return path;
    }

    struct TempFileGuard {
        std::string path{};

        ~TempFileGuard() noexcept {
            if (!path.empty()) {
                std::remove(path.c_str());
            }
        }
    };

    [[nodiscard]] bool writeTextFile(const std::string& path, std::string_view content) {
        std::ofstream out{path, std::ios::binary | std::ios::trunc};
        if (!out.is_open()) {
            return false;
        }
        out.write(content.data(), static_cast<std::streamsize>(content.size()));
        out.flush();
        return out.good();
    }

    struct CallbackSpy {
        int  init_calls{0};
        int  fixed_calls{0};
        int  update_calls{0};
        int  render_calls{0};
        int  shutdown_calls{0};
        bool fail_init{false};
        bool exit_on_fixed{false};
        bool exit_on_update{false};
    };

    [[nodiscard]] base::Result<void> spyInit(void* user_state) {
        auto* spy = static_cast<CallbackSpy*>(user_state);
        ++spy->init_calls;
        if (spy->fail_init) {
            return base::makeUnexpected(base::ErrorCode::InvalidState, "Intentional init failure.");
        }
        return {};
    }

    engine::StepStatus spyFixed(void* user_state, float /*fixed_delta_seconds*/) {
        auto* spy = static_cast<CallbackSpy*>(user_state);
        ++spy->fixed_calls;
        return spy->exit_on_fixed ? engine::StepStatus::Exit : engine::StepStatus::Continue;
    }

    engine::StepStatus spyUpdate(void* user_state, const engine::FrameContext& /*frame*/) {
        auto* spy = static_cast<CallbackSpy*>(user_state);
        ++spy->update_calls;
        return spy->exit_on_update ? engine::StepStatus::Exit : engine::StepStatus::Continue;
    }

    [[nodiscard]] base::Result<void> spyRender(void* user_state, const engine::FrameContext& /*frame*/) {
        auto* spy = static_cast<CallbackSpy*>(user_state);
        ++spy->render_calls;
        return {};
    }

    void spyShutdown(void* user_state) noexcept {
        auto* spy = static_cast<CallbackSpy*>(user_state);
        ++spy->shutdown_calls;
    }
}

static_assert(!std::is_polymorphic_v<engine::StepApp>);
static_assert(!std::is_polymorphic_v<engine::FixedStepClock>);
static_assert(!std::is_polymorphic_v<engine::FrameContext>);
static_assert(!std::is_polymorphic_v<engine::AppCallbacks>);
static_assert(!std::is_polymorphic_v<engine::Scene>);
static_assert(!std::is_polymorphic_v<engine::TransformComponent>);
static_assert(!std::is_polymorphic_v<engine::MeshRendererComponent>);
static_assert(!std::is_polymorphic_v<engine::SpriteRendererComponent>);
static_assert(!std::is_polymorphic_v<engine::CameraComponent>);
static_assert(!std::is_polymorphic_v<engine::LightComponent>);
static_assert(!std::is_polymorphic_v<engine::NameComponent>);
static_assert(!std::is_polymorphic_v<engine::AssetRegistry>);
static_assert(!std::is_polymorphic_v<engine::BehaviorNode>);
static_assert(!std::is_polymorphic_v<engine::BehaviorEdge>);
static_assert(!std::is_polymorphic_v<engine::BehaviorInputState>);
static_assert(!std::is_polymorphic_v<engine::BehaviorGraph>);
static_assert(!std::is_polymorphic_v<engine::SceneRuntime>);
static_assert(base::PinnedObject<engine::SceneRuntime>);

ARU_TEST("engine.FixedStepClock and StepApp lifecycle") {
    auto clock = engine::FixedStepClock{};
    ARU_EXPECT_EQ(clock.max_sub_steps_per_frame, uint32_t{4u});

    // Non-finite and negative frame deltas are sanitized to 0.0f.
    ARU_EXPECT_EQ(clock.beginFrame(std::numeric_limits<float>::quiet_NaN()), uint32_t{0u});
    ARU_EXPECT_EQ(clock.beginFrame(std::numeric_limits<float>::infinity()), uint32_t{0u});
    ARU_EXPECT_EQ(clock.beginFrame(-std::numeric_limits<float>::infinity()), uint32_t{0u});
    ARU_EXPECT_EQ(clock.beginFrame(-0.25f), uint32_t{0u});
    ARU_EXPECT(approxEq(clock.accumulator, 0.0f));
    ARU_EXPECT(approxEq(static_cast<float>(clock.elapsed_seconds), 0.0f));
    ARU_EXPECT(approxEq(clock.alpha(), 0.0f));
    ARU_EXPECT_EQ(clock.total_fixed_steps, uint64_t{0u});
    ARU_EXPECT_EQ(clock.frame_index, uint64_t{4u});

    // Large dt (0.5s) is clamped to max_frame_delta_seconds (0.1s) and capped to max_sub_steps_per_frame (4).
    const auto steps = clock.beginFrame(0.5f);
    ARU_EXPECT_EQ(steps, clock.max_sub_steps_per_frame);
    ARU_EXPECT_EQ(steps, uint32_t{4u});
    ARU_EXPECT(clock.alpha() >= 0.0f && clock.alpha() <= 1.0f);
    ARU_EXPECT(std::isfinite(clock.alpha()));
    ARU_EXPECT(approxEq(static_cast<float>(clock.elapsed_seconds), clock.max_frame_delta_seconds));
    ARU_EXPECT(approxEq(static_cast<float>(clock.fixed_elapsed_seconds), static_cast<float>(steps) * clock.fixed_delta_seconds));
    ARU_EXPECT_EQ(clock.total_fixed_steps, uint64_t{4u});
    for (auto s = uint32_t{0u}; s < steps; ++s) {
        const auto expected_substep = static_cast<double>(s + 1u) * static_cast<double>(clock.fixed_delta_seconds);
        ARU_EXPECT(approxEq(static_cast<float>(clock.substepElapsedSeconds(s, steps)), static_cast<float>(expected_substep)));
    }
    ARU_EXPECT(approxEq(static_cast<float>(clock.substepElapsedSeconds(0u, 0u)), static_cast<float>(clock.fixed_elapsed_seconds)));

    // Even with a larger max_frame_delta_seconds, steps stay capped at 4 and alpha stays in [0, 1].
    clock.reset();
    ARU_EXPECT_EQ(clock.frame_index, uint64_t{0u});
    ARU_EXPECT_EQ(clock.total_fixed_steps, uint64_t{0u});
    ARU_EXPECT(approxEq(static_cast<float>(clock.fixed_elapsed_seconds), 0.0f));
    clock.max_frame_delta_seconds = 1.0f;
    ARU_EXPECT_EQ(clock.beginFrame(0.5f), uint32_t{4u});
    ARU_EXPECT(clock.alpha() >= 0.0f && clock.alpha() <= 1.0f);

    // StepApp failed init leaves isInitialized() false.
    auto fail_spy = CallbackSpy{.fail_init = true};
    auto fail_app = engine::StepApp{engine::AppCallbacks{
        .on_init       = &spyInit,
        .on_fixed_tick = &spyFixed,
        .on_update     = &spyUpdate,
        .on_render     = &spyRender,
        .on_shutdown   = &spyShutdown,
        .user_state    = &fail_spy
    }};
    const auto fail_init_res = fail_app.init();
    ARU_EXPECT(!fail_init_res.has_value());
    if (!fail_init_res.has_value()) {
        ARU_EXPECT_EQ(fail_init_res.error().code, base::ErrorCode::InvalidState);
    }
    ARU_EXPECT(!fail_app.isInitialized());

    // StepApp full lifecycle.
    auto spy = CallbackSpy{};
    auto app = engine::StepApp{engine::AppCallbacks{
        .on_init       = &spyInit,
        .on_fixed_tick = &spyFixed,
        .on_update     = &spyUpdate,
        .on_render     = &spyRender,
        .on_shutdown   = &spyShutdown,
        .user_state    = &spy
    }};

    ARU_EXPECT(!app.isInitialized());
    const auto step_before_init = app.step(1.0f / 60.0f);
    ARU_EXPECT(!step_before_init.has_value());
    if (!step_before_init.has_value()) {
        ARU_EXPECT_EQ(step_before_init.error().code, base::ErrorCode::InvalidState);
    }

    ARU_EXPECT(app.init().has_value());
    ARU_EXPECT(app.isInitialized());
    ARU_EXPECT_EQ(spy.init_calls, 1);

    const auto double_init = app.init();
    ARU_EXPECT(!double_init.has_value());
    if (!double_init.has_value()) {
        ARU_EXPECT_EQ(double_init.error().code, base::ErrorCode::InvalidState);
    }
    ARU_EXPECT_EQ(spy.init_calls, 1);

    const auto step_res = app.step(0.05f);
    ARU_EXPECT(step_res.has_value());
    if (step_res.has_value()) {
        ARU_EXPECT_EQ(step_res.value(), engine::StepStatus::Continue);
    }
    ARU_EXPECT(spy.fixed_calls >= 2);
    ARU_EXPECT_EQ(spy.update_calls, 1);
    ARU_EXPECT_EQ(spy.render_calls, 1);

    // Callback returning StepStatus::Exit propagates Exit cleanly.
    spy.exit_on_update = true;
    const auto exit_update_res = app.step(1.0f / 60.0f);
    ARU_EXPECT(exit_update_res.has_value());
    if (exit_update_res.has_value()) {
        ARU_EXPECT_EQ(exit_update_res.value(), engine::StepStatus::Exit);
    }
    ARU_EXPECT_EQ(spy.update_calls, 2);
    ARU_EXPECT_EQ(spy.render_calls, 1);

    spy.exit_on_update = false;
    spy.exit_on_fixed  = true;
    const auto exit_fixed_res = app.step(1.0f / 60.0f);
    ARU_EXPECT(exit_fixed_res.has_value());
    if (exit_fixed_res.has_value()) {
        ARU_EXPECT_EQ(exit_fixed_res.value(), engine::StepStatus::Exit);
    }
    ARU_EXPECT_EQ(spy.update_calls, 2);
    ARU_EXPECT_EQ(spy.render_calls, 1);

    app.shutdown();
    ARU_EXPECT(!app.isInitialized());
    ARU_EXPECT_EQ(spy.shutdown_calls, 1);

    // Second shutdown is a safe no-op.
    app.shutdown();
    ARU_EXPECT_EQ(spy.shutdown_calls, 1);
}

ARU_TEST("engine.Scene Sparse-Set ECS, hierarchy, and stale handles") {
    engine::Scene scene{};
    ARU_EXPECT_EQ(scene.entityCount(), static_cast<size_t>(0u));
    ARU_EXPECT(!scene.isAlive(engine::EntityId{}));
    ARU_EXPECT_EQ(scene.entityUid(engine::EntityId{}), uint64_t{0u});
    ARU_EXPECT(!scene.destroyEntity(engine::EntityId{}));

    // Create and destroy entity -> stale handle rejected everywhere.
    const engine::EntityId e0 = scene.createEntity("First");
    ARU_EXPECT(scene.isAlive(e0));
    const uint64_t e0Uid = scene.entityUid(e0);
    ARU_EXPECT(e0Uid != 0u);
    ARU_EXPECT_EQ(scene.findEntityByUid(e0Uid), e0);
    ARU_EXPECT(scene.addMeshRenderer(e0, engine::MeshRendererComponent{.mesh_kind = engine::PrimitiveMeshKind::Cube}));
    ARU_EXPECT(scene.meshRenderers().has(e0));
    ARU_EXPECT(scene.meshRenderers().get(e0) != nullptr);

    ARU_EXPECT(scene.destroyEntity(e0));
    ARU_EXPECT(!scene.destroyEntity(e0));
    ARU_EXPECT(!scene.isAlive(e0));
    ARU_EXPECT_EQ(scene.entityUid(e0), uint64_t{0u});
    ARU_EXPECT(!scene.findEntityByUid(e0Uid).isValid());
    ARU_EXPECT(!scene.meshRenderers().has(e0));
    ARU_EXPECT(scene.meshRenderers().get(e0) == nullptr);
    ARU_EXPECT(!scene.meshRenderers().remove(e0));
    ARU_EXPECT(!scene.transforms().has(e0));
    ARU_EXPECT(scene.transforms().get(e0) == nullptr);
    ARU_EXPECT(!scene.transforms().remove(e0));

    // ABA slot reuse produces a new generation and keeps stale handle dead.
    const engine::EntityId e0Reused = scene.createEntity("Reused");
    ARU_EXPECT(e0Reused.index == e0.index);
    ARU_EXPECT(e0Reused.generation != e0.generation);
    ARU_EXPECT(scene.isAlive(e0Reused));
    ARU_EXPECT(!scene.isAlive(e0));
    ARU_EXPECT_EQ(scene.entityUid(e0), uint64_t{0u});
    ARU_EXPECT(!scene.meshRenderers().has(e0));
    ARU_EXPECT(!scene.meshRenderers().remove(e0));

    // ComponentPool swap-and-pop integrity when removing first, middle, and last elements.
    engine::ComponentPool<int> intPool{};
    const engine::EntityId     p0 = scene.createEntity("P0");
    const engine::EntityId     p1 = scene.createEntity("P1");
    const engine::EntityId     p2 = scene.createEntity("P2");
    const engine::EntityId     p3 = scene.createEntity("P3");
    const engine::EntityId     p4 = scene.createEntity("P4");
    ARU_EXPECT(intPool.emplace(p0, 10) != nullptr);
    ARU_EXPECT(intPool.emplace(p1, 20) != nullptr);
    ARU_EXPECT(intPool.emplace(p2, 30) != nullptr);
    ARU_EXPECT(intPool.emplace(p3, 40) != nullptr);
    ARU_EXPECT(intPool.emplace(p4, 50) != nullptr);
    ARU_EXPECT_EQ(intPool.size(), static_cast<size_t>(5u));

    // Remove first (swaps p4 into index 0).
    ARU_EXPECT(intPool.remove(p0));
    ARU_EXPECT(!intPool.has(p0));
    ARU_EXPECT(intPool.get(p0) == nullptr);
    ARU_EXPECT_EQ(intPool.size(), static_cast<size_t>(4u));
    ARU_EXPECT(intPool.get(p4) != nullptr && *intPool.get(p4) == 50);
    ARU_EXPECT(intPool.get(p1) != nullptr && *intPool.get(p1) == 20);
    ARU_EXPECT(intPool.get(p2) != nullptr && *intPool.get(p2) == 30);
    ARU_EXPECT(intPool.get(p3) != nullptr && *intPool.get(p3) == 40);

    // Remove middle (p2).
    ARU_EXPECT(intPool.remove(p2));
    ARU_EXPECT(!intPool.has(p2));
    ARU_EXPECT_EQ(intPool.size(), static_cast<size_t>(3u));
    ARU_EXPECT(intPool.get(p4) != nullptr && *intPool.get(p4) == 50);
    ARU_EXPECT(intPool.get(p1) != nullptr && *intPool.get(p1) == 20);
    ARU_EXPECT(intPool.get(p3) != nullptr && *intPool.get(p3) == 40);

    // Remove last remaining entity in dense array.
    const engine::EntityId lastDense = intPool.entities().back();
    ARU_EXPECT(intPool.remove(lastDense));
    ARU_EXPECT(!intPool.has(lastDense));
    ARU_EXPECT_EQ(intPool.size(), static_cast<size_t>(2u));
    for (const engine::EntityId remaining : intPool.entities()) {
        ARU_EXPECT(intPool.has(remaining));
        ARU_EXPECT(intPool.get(remaining) != nullptr);
    }

    // createEntityWithUid: explicit UID preserved, 0 and duplicate receive fresh unique UIDs.
    const engine::EntityId explicitEnt = scene.createEntityWithUid(777u, "Explicit777");
    ARU_EXPECT_EQ(scene.entityUid(explicitEnt), uint64_t{777u});
    ARU_EXPECT_EQ(scene.findEntityByUid(777u), explicitEnt);

    const engine::EntityId zeroUidEnt = scene.createEntityWithUid(0u, "ZeroUid");
    const engine::EntityId dupUidEnt  = scene.createEntityWithUid(777u, "DupUid");
    ARU_EXPECT(scene.entityUid(zeroUidEnt) != 0u);
    ARU_EXPECT(scene.entityUid(dupUidEnt) != 0u);
    ARU_EXPECT(scene.entityUid(dupUidEnt) != uint64_t{777u});
    ARU_EXPECT(scene.entityUid(dupUidEnt) != scene.entityUid(zeroUidEnt));

    // Parent-child worldMatrix / worldPosition composition and cycle rejection.
    const engine::EntityId parent = scene.createEntity("Parent");
    const engine::EntityId child  = scene.createEntity("Child");
    const engine::EntityId grand  = scene.createEntity("Grandchild");

    if (auto* tr = scene.transforms().get(parent)) {
        tr->position = {10.0f, 2.0f, -4.0f};
        tr->scale    = {2.0f, 2.0f, 2.0f};
    }
    if (auto* tr = scene.transforms().get(child)) {
        tr->position = {1.0f, 3.0f, 0.5f};
    }
    if (auto* tr = scene.transforms().get(grand)) {
        tr->position = {0.0f, 1.0f, 2.0f};
    }

    // Reject self-parent and dead parent.
    ARU_EXPECT(!scene.setParent(parent, parent));
    ARU_EXPECT(!scene.setParent(child, e0));
    ARU_EXPECT(scene.setParent(child, parent));
    ARU_EXPECT(scene.setParent(grand, child));

    const math::Mat4 expectedChildWorld =
        scene.transforms().get(parent)->localMatrix() * scene.transforms().get(child)->localMatrix();
    const math::Mat4 actualChildWorld = scene.worldMatrix(child);
    for (int col = 0; col < 4; ++col) {
        ARU_EXPECT(vec4ApproxEq(actualChildWorld[col], expectedChildWorld[col]));
    }
    ARU_EXPECT(vec3ApproxEq(scene.worldPosition(child), math::Vec3{12.0f, 8.0f, -3.0f}));
    ARU_EXPECT(vec3ApproxEq(scene.worldPosition(grand), math::Vec3{12.0f, 10.0f, 1.0f}));

    // Reject 2-node cycle and 3-node cycle.
    ARU_EXPECT(!scene.setParent(parent, child));
    ARU_EXPECT(!scene.setParent(parent, grand));

    // Destroying parent detaches surviving child.
    ARU_EXPECT(scene.destroyEntity(parent));
    ARU_EXPECT(scene.isAlive(child));
    ARU_EXPECT(!scene.transforms().get(child)->parent.isValid());
    ARU_EXPECT(vec3ApproxEq(scene.worldPosition(child), math::Vec3{1.0f, 3.0f, 0.5f}));

    // Deep parent chain (40 levels) must not truncate at depth 32.
    auto prev_node = scene.createEntity("Chain0");
    if (auto* tr = scene.transforms().get(prev_node)) {
        tr->position = {1.0f, 0.0f, 0.0f};
    }
    for (auto level = uint32_t{1u}; level < 40u; ++level) {
        const auto next_node = scene.createEntity("ChainNode");
        if (auto* tr = scene.transforms().get(next_node)) {
            tr->position = {1.0f, 0.0f, 0.0f};
        }
        ARU_EXPECT(scene.setParent(next_node, prev_node));
        prev_node = next_node;
    }
    ARU_EXPECT(vec3ApproxEq(scene.worldPosition(prev_node), math::Vec3{40.0f, 0.0f, 0.0f}));

    // Scene::clear() invalidates previously issued EntityId handles.
    scene.clear();
    ARU_EXPECT_EQ(scene.entityCount(), static_cast<size_t>(0u));
    ARU_EXPECT(!scene.isAlive(child));
    ARU_EXPECT(!scene.isAlive(grand));
    ARU_EXPECT_EQ(scene.entityUid(child), uint64_t{0u});

    // seedDefaultShowcaseScene() creates 6 expected entities.
    engine::seedDefaultShowcaseScene(scene);
    ARU_EXPECT_EQ(scene.entityCount(), static_cast<size_t>(6u));
    ARU_EXPECT(scene.findEntityByName("Pyramid3D").isValid());
    ARU_EXPECT(scene.findEntityByName("PedestalCube").isValid());
    ARU_EXPECT(scene.findEntityByName("OrbitSphere").isValid());
    ARU_EXPECT(scene.findEntityByName("MainCamera").isValid());
    ARU_EXPECT(scene.findEntityByName("SunLight").isValid());
    ARU_EXPECT(scene.findEntityByName("HeroSprite").isValid());
}

ARU_TEST("engine.Arucsn Serializer round-trip and error resilience") {
    engine::Scene srcScene{};
    engine::seedDefaultShowcaseScene(srcScene);

    const engine::EntityId pyramid = srcScene.findEntityByName("Pyramid3D");
    ARU_EXPECT(pyramid.isValid());

    const auto custom = srcScene.createEntityWithUid(9001u, "CustomRig");
    ARU_EXPECT(srcScene.setParent(custom, pyramid));
    if (auto* tr = srcScene.transforms().get(custom)) {
        tr->position       = {1.25f, -2.5f, 3.75f};
        tr->rotation_euler = {0.35f, -1.15f, 0.65f};
        tr->scale          = {1.5f, 0.75f, 2.25f};
    }
    ARU_EXPECT(srcScene.addMeshRenderer(custom, engine::MeshRendererComponent{
        .mesh_kind  = engine::PrimitiveMeshKind::Plane,
        .color      = {0.25f, 0.5f, 0.75f, 0.9f},
        .rim_color  = {0.9f, 0.4f, 0.2f, 0.6f},
        .rim_power  = 4.25f,
        .visible    = false,
        .spin_speed = 1.75f
    }));
    ARU_EXPECT(srcScene.addSpriteRenderer(custom, engine::SpriteRendererComponent{
        .size             = {96.0f, 64.0f},
        .origin           = {0.25f, 0.75f},
        .color            = {0.8f, 0.7f, 0.6f, 0.5f},
        .sort_layer       = 5.5f,
        .use_icon_texture = true,
        .visible          = false
    }));
    ARU_EXPECT(srcScene.addCamera(custom, engine::CameraComponent{
        .fov_y_radians = 1.05f,
        .near_plane    = 0.25f,
        .far_plane     = 350.0f,
        .primary       = false
    }));
    ARU_EXPECT(srcScene.addLight(custom, engine::LightComponent{
        .direction    = {-0.2f, -0.9f, 0.3f},
        .intensity    = 2.35f,
        .sky_color    = {0.1f, 0.2f, 0.3f, 1.0f},
        .ground_color = {0.4f, 0.3f, 0.2f, 1.0f},
        .enabled      = false
    }));

    const auto text = engine::serializeSceneToArucsn(srcScene, "QA RoundTrip");
    ARU_EXPECT(!text.empty());

    auto       dst_scene      = engine::Scene{};
    auto       dst_name       = std::string{};
    const auto round_trip_res = engine::deserializeSceneFromArucsn(text, dst_scene, &dst_name);
    ARU_EXPECT(round_trip_res.has_value());
    if (round_trip_res.has_value()) {
        ARU_EXPECT_EQ(dst_name, std::string{"QA RoundTrip"});
        ARU_EXPECT_EQ(dst_scene.entityCount(), srcScene.entityCount());

        for (const auto src_id : srcScene.entities()) {
            const auto uid    = srcScene.entityUid(src_id);
            const auto dst_id = dst_scene.findEntityByUid(uid);
            ARU_EXPECT(dst_id.isValid());
            if (!dst_id.isValid()) {
                continue;
            }
            const auto* src_name_comp = srcScene.names().get(src_id);
            const auto* dst_name_comp = dst_scene.names().get(dst_id);
            ARU_EXPECT(src_name_comp != nullptr && dst_name_comp != nullptr && src_name_comp->name == dst_name_comp->name);

            const auto* src_tr = srcScene.transforms().get(src_id);
            const auto* dst_tr = dst_scene.transforms().get(dst_id);
            ARU_EXPECT(src_tr != nullptr && dst_tr != nullptr);
            if (src_tr != nullptr && dst_tr != nullptr) {
                ARU_EXPECT(vec3ApproxEq(src_tr->position, dst_tr->position));
                ARU_EXPECT(vec3ApproxEq(src_tr->rotation_euler, dst_tr->rotation_euler));
                ARU_EXPECT(vec3ApproxEq(src_tr->scale, dst_tr->scale));
                ARU_EXPECT_EQ(srcScene.entityUid(src_tr->parent), dst_scene.entityUid(dst_tr->parent));
            }
        }

        const auto  dst_custom = dst_scene.findEntityByUid(9001u);
        ARU_EXPECT(dst_custom.isValid());
        const auto* mesh   = dst_scene.meshRenderers().get(dst_custom);
        const auto* sprite = dst_scene.spriteRenderers().get(dst_custom);
        const auto* camera = dst_scene.cameras().get(dst_custom);
        const auto* light  = dst_scene.lights().get(dst_custom);
        ARU_EXPECT(mesh != nullptr && sprite != nullptr && camera != nullptr && light != nullptr);
        if (mesh != nullptr) {
            ARU_EXPECT_EQ(mesh->mesh_kind, engine::PrimitiveMeshKind::Plane);
            ARU_EXPECT(vec4ApproxEq(mesh->color, {0.25f, 0.5f, 0.75f, 0.9f}));
            ARU_EXPECT(vec4ApproxEq(mesh->rim_color, {0.9f, 0.4f, 0.2f, 0.6f}));
            ARU_EXPECT(approxEq(mesh->rim_power, 4.25f));
            ARU_EXPECT(!mesh->visible);
            ARU_EXPECT(approxEq(mesh->spin_speed, 1.75f));
        }
        if (sprite != nullptr) {
            ARU_EXPECT(vec2ApproxEq(sprite->size, {96.0f, 64.0f}));
            ARU_EXPECT(vec2ApproxEq(sprite->origin, {0.25f, 0.75f}));
            ARU_EXPECT(vec4ApproxEq(sprite->color, {0.8f, 0.7f, 0.6f, 0.5f}));
            ARU_EXPECT(approxEq(sprite->sort_layer, 5.5f));
            ARU_EXPECT(sprite->use_icon_texture);
            ARU_EXPECT(!sprite->visible);
        }
        if (camera != nullptr) {
            ARU_EXPECT(approxEq(camera->fov_y_radians, 1.05f));
            ARU_EXPECT(approxEq(camera->near_plane, 0.25f));
            ARU_EXPECT(approxEq(camera->far_plane, 350.0f));
            ARU_EXPECT(!camera->primary);
        }
        if (light != nullptr) {
            ARU_EXPECT(vec3ApproxEq(light->direction, {-0.2f, -0.9f, 0.3f}));
            ARU_EXPECT(approxEq(light->intensity, 2.35f));
            ARU_EXPECT(vec4ApproxEq(light->sky_color, {0.1f, 0.2f, 0.3f, 1.0f}));
            ARU_EXPECT(vec4ApproxEq(light->ground_color, {0.4f, 0.3f, 0.2f, 1.0f}));
            ARU_EXPECT(!light->enabled);
        }
    }

    // Error resilience: every malformed input returns InvalidArgument and does NOT mutate destination Scene.
    engine::Scene guardedScene{};
    const auto    sentinelId = guardedScene.createEntityWithUid(42u, "Sentinel");
    if (auto* tr = guardedScene.transforms().get(sentinelId)) {
        tr->position = {7.0f, 8.0f, 9.0f};
    }
    std::string guardedName = "OriginalName";

    const auto expectRejectedNoMutate = [&aruTestCtx, &guardedScene, &guardedName](std::string_view badText) {
        const auto res = engine::deserializeSceneFromArucsn(badText, guardedScene, &guardedName);
        ARU_EXPECT(!res.has_value());
        if (!res.has_value()) {
            ARU_EXPECT_EQ(res.error().code, base::ErrorCode::InvalidArgument);
        }
        ARU_EXPECT_EQ(guardedScene.entityCount(), static_cast<size_t>(1u));
        const engine::EntityId check = guardedScene.findEntityByUid(42u);
        ARU_EXPECT(check.isValid());
        const auto* nameComp = guardedScene.names().get(check);
        ARU_EXPECT(nameComp != nullptr && nameComp->name == "Sentinel");
        const auto* tr = guardedScene.transforms().get(check);
        ARU_EXPECT(tr != nullptr && vec3ApproxEq(tr->position, {7.0f, 8.0f, 9.0f}));
        ARU_EXPECT_EQ(guardedName, std::string{"OriginalName"});
    };

    expectRejectedNoMutate("BAD_HEADER 99\n[scene]\nname = Nope\n");
    expectRejectedNoMutate("ARUCSN 1\n[entity 5]\nname = A\n[entity 5]\nname = B\n");
    expectRejectedNoMutate("ARUCSN 1\n[entity 1]\nname = Child\nparent = 999\n");
    expectRejectedNoMutate("ARUCSN 1\n[entity 1]\nname = A\nparent = 2\n[entity 2]\nname = B\nparent = 1\n");
    expectRejectedNoMutate("ARUCSN 1\n[entity 1]\nname = BadFloat\ntransform.pos = 1.0abc, 2.0, 3.0\n");
    expectRejectedNoMutate("ARUCSN 1\n[entity 1]\nname = BadMesh\nmesh.kind = Teapot\n");
    expectRejectedNoMutate("ARUCSN 1\n[entity 1]\nname = BadKey\nunknown.prop = 123\n");

    // File IO round-trip under %TEMP% with guaranteed cleanup.
    TempFileGuard tempFile{.path = makeTempFilePath("scene_rt", ".arucsn")};
    ARU_EXPECT(!tempFile.path.empty());
    if (!tempFile.path.empty()) {
        ARU_EXPECT(engine::saveSceneFile(srcScene, tempFile.path, "DiskScene").has_value());

        engine::Scene loadedScene{};
        std::string   loadedName{};
        ARU_EXPECT(engine::loadSceneFile(tempFile.path, loadedScene, &loadedName).has_value());
        ARU_EXPECT_EQ(loadedName, std::string{"DiskScene"});
        ARU_EXPECT_EQ(loadedScene.entityCount(), srcScene.entityCount());
        ARU_EXPECT(loadedScene.findEntityByUid(9001u).isValid());

        const auto emptySave = engine::saveSceneFile(srcScene, "", "Empty");
        ARU_EXPECT(!emptySave.has_value());
        if (!emptySave.has_value()) {
            ARU_EXPECT_EQ(emptySave.error().code, base::ErrorCode::InvalidArgument);
        }

        const auto emptyLoad = engine::loadSceneFile("", loadedScene, &loadedName);
        ARU_EXPECT(!emptyLoad.has_value());
        if (!emptyLoad.has_value()) {
            ARU_EXPECT_EQ(emptyLoad.error().code, base::ErrorCode::InvalidArgument);
        }

        const auto missingLoad = engine::loadSceneFile(tempFile.path + ".missing.arucsn", loadedScene, &loadedName);
        ARU_EXPECT(!missingLoad.has_value());
        if (!missingLoad.has_value()) {
            ARU_EXPECT_EQ(missingLoad.error().code, base::ErrorCode::IoFailure);
        }
    }
}

ARU_TEST("engine.AssetRegistry async-ready IO lifecycle") {
    TempFileGuard tempFile{.path = makeTempFilePath("asset_io", ".txt")};
    ARU_EXPECT(!tempFile.path.empty());
    if (tempFile.path.empty()) {
        return;
    }

    constexpr std::string_view initialContent = "Hello Arunimesta AssetRegistry!";
    constexpr std::string_view updatedContent = "Reloaded payload v2.";
    ARU_EXPECT(writeTextFile(tempFile.path, initialContent));

    engine::AssetRegistry registry{};
    ARU_EXPECT_EQ(registry.assetCount(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(registry.pendingCount(), static_cast<size_t>(0u));

    // Request load -> Pending, text empty, pendingCount == 1.
    const engine::AssetId id = registry.requestLoad(engine::AssetKind::Text, tempFile.path);
    ARU_EXPECT(id.isValid());
    ARU_EXPECT(registry.isAlive(id));
    ARU_EXPECT_EQ(registry.status(id), engine::AssetStatus::Pending);
    ARU_EXPECT_EQ(registry.pendingCount(), static_cast<size_t>(1u));
    ARU_EXPECT(registry.text(id).empty());
    ARU_EXPECT(registry.error(id) == nullptr);

    // Duplicate request without forceReload returns same ID without duplicating queue entry.
    const engine::AssetId dupId = registry.requestLoad(engine::AssetKind::Text, tempFile.path, false);
    ARU_EXPECT_EQ(dupId, id);
    ARU_EXPECT_EQ(registry.pendingCount(), static_cast<size_t>(1u));
    ARU_EXPECT_EQ(registry.assetCount(), static_cast<size_t>(1u));

    // pollPending resolves to Ready with exact content.
    ARU_EXPECT_EQ(registry.pollPending(), uint32_t{1u});
    ARU_EXPECT_EQ(registry.pendingCount(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(registry.status(id), engine::AssetStatus::Ready);
    ARU_EXPECT_EQ(registry.text(id), initialContent);
    ARU_EXPECT_EQ(registry.bytes(id).size(), initialContent.size());
    ARU_EXPECT(registry.error(id) == nullptr);

    // forceReload resets to Pending without duplicating queue and loads updated file content.
    ARU_EXPECT(writeTextFile(tempFile.path, updatedContent));
    const engine::AssetId reloadId = registry.requestLoad(engine::AssetKind::Text, tempFile.path, true);
    ARU_EXPECT_EQ(reloadId, id);
    ARU_EXPECT_EQ(registry.status(id), engine::AssetStatus::Pending);
    ARU_EXPECT_EQ(registry.pendingCount(), static_cast<size_t>(1u));
    ARU_EXPECT(registry.text(id).empty());

    // Repeating forceReload while pending must not duplicate queue entry.
    const engine::AssetId reloadId2 = registry.requestLoad(engine::AssetKind::Text, tempFile.path, true);
    ARU_EXPECT_EQ(reloadId2, id);
    ARU_EXPECT_EQ(registry.pendingCount(), static_cast<size_t>(1u));

    ARU_EXPECT_EQ(registry.pollPending(), uint32_t{1u});
    ARU_EXPECT_EQ(registry.status(id), engine::AssetStatus::Ready);
    ARU_EXPECT_EQ(registry.text(id), updatedContent);

    // Missing file transitions to Failed with non-null error.
    const engine::AssetId missingId = registry.requestLoad(engine::AssetKind::Text, tempFile.path + ".missing.txt");
    ARU_EXPECT_EQ(registry.pollPending(), uint32_t{1u});
    ARU_EXPECT_EQ(registry.status(missingId), engine::AssetStatus::Failed);
    ARU_EXPECT(registry.error(missingId) != nullptr);
    if (const base::Error* err = registry.error(missingId)) {
        ARU_EXPECT_EQ(err->code, base::ErrorCode::IoFailure);
    }

    // Empty URI fails cleanly.
    const engine::AssetId emptyUriId = registry.requestLoad(engine::AssetKind::Binary, "");
    ARU_EXPECT_EQ(registry.pollPending(), uint32_t{1u});
    ARU_EXPECT_EQ(registry.status(emptyUriId), engine::AssetStatus::Failed);
    ARU_EXPECT(registry.error(emptyUriId) != nullptr);
    if (const base::Error* err = registry.error(emptyUriId)) {
        ARU_EXPECT_EQ(err->code, base::ErrorCode::InvalidArgument);
    }

    // Unloading a pending handle removes it safely and invalidates the handle.
    const engine::AssetId pendingUnloadId = registry.requestLoad(engine::AssetKind::Binary, tempFile.path);
    ARU_EXPECT_EQ(registry.status(pendingUnloadId), engine::AssetStatus::Pending);
    ARU_EXPECT_EQ(registry.pendingCount(), static_cast<size_t>(1u));
    ARU_EXPECT(registry.unload(pendingUnloadId));
    ARU_EXPECT(!registry.isAlive(pendingUnloadId));
    ARU_EXPECT_EQ(registry.status(pendingUnloadId), engine::AssetStatus::Failed);
    ARU_EXPECT_EQ(registry.pendingCount(), static_cast<size_t>(0u));
    ARU_EXPECT(!registry.unload(pendingUnloadId));
}

ARU_TEST("engine.BehaviorGraph DAG invariants and evaluateBehaviorStep") {
    engine::BehaviorGraph graph{};
    ARU_EXPECT_EQ(graph.nodeCount(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(graph.edgeCount(), static_cast<size_t>(0u));

    // addNode and addNodeWithId (0 and collision assign fresh unique IDs).
    const uint32_t n1 = graph.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::OnTick});
    ARU_EXPECT(n1 != 0u);
    const uint32_t nExplicit = graph.addNodeWithId(50u, engine::BehaviorNode{.kind = engine::BehaviorNodeKind::RotateEntity});
    ARU_EXPECT_EQ(nExplicit, uint32_t{50u});
    const uint32_t nZero = graph.addNodeWithId(0u, engine::BehaviorNode{.kind = engine::BehaviorNodeKind::MoveEntity});
    ARU_EXPECT(nZero != 0u && nZero != n1 && nZero != nExplicit);
    const uint32_t nCollide = graph.addNodeWithId(50u, engine::BehaviorNode{.kind = engine::BehaviorNodeKind::SetColor});
    ARU_EXPECT(nCollide != 0u && nCollide != n1 && nCollide != nExplicit && nCollide != nZero);
    ARU_EXPECT_EQ(graph.nodeCount(), static_cast<size_t>(4u));

    // connect rejects missing node, self-loop, duplicate edge, 2-node and 3-node cycles.
    ARU_EXPECT(!graph.connect(0u, n1));
    ARU_EXPECT(!graph.connect(n1, 0u));
    ARU_EXPECT(!graph.connect(n1, 9999u));
    ARU_EXPECT(!graph.connect(9999u, n1));
    ARU_EXPECT(!graph.connect(n1, n1));
    ARU_EXPECT(graph.connect(n1, nExplicit));
    ARU_EXPECT(!graph.connect(n1, nExplicit)); // duplicate
    ARU_EXPECT(!graph.connect(nExplicit, n1)); // 2-node cycle
    ARU_EXPECT(graph.connect(nExplicit, nZero));
    ARU_EXPECT(!graph.connect(nZero, n1)); // 3-node cycle
    ARU_EXPECT_EQ(graph.edgeCount(), static_cast<size_t>(2u));

    // disconnect removes exact edge and returns false when absent.
    ARU_EXPECT(graph.disconnect(nExplicit, nZero));
    ARU_EXPECT(!graph.disconnect(nExplicit, nZero));
    ARU_EXPECT_EQ(graph.edgeCount(), static_cast<size_t>(1u));

    // removeNode removes incident edges.
    ARU_EXPECT(graph.connect(nExplicit, nCollide));
    ARU_EXPECT_EQ(graph.edgeCount(), static_cast<size_t>(2u));
    ARU_EXPECT(graph.removeNode(nExplicit));
    ARU_EXPECT(!graph.removeNode(nExplicit));
    ARU_EXPECT(graph.findNode(nExplicit) == nullptr);
    ARU_EXPECT_EQ(graph.edgeCount(), static_cast<size_t>(0u));

    // Verify all 4 trigger kinds and all 6 action kinds via evaluateBehaviorStep().
    auto       scene = engine::Scene{};
    const auto ent   = scene.createEntityWithUid(100u, "Actor");
    ARU_EXPECT(scene.addMeshRenderer(ent, engine::MeshRendererComponent{
        .mesh_kind = engine::PrimitiveMeshKind::Cube,
        .color     = {0.1f, 0.2f, 0.3f, 1.0f},
        .visible   = true
    }));
    ARU_EXPECT(scene.addSpriteRenderer(ent, engine::SpriteRendererComponent{
        .color   = {0.1f, 0.2f, 0.3f, 1.0f},
        .visible = true
    }));

    auto&      sg          = scene.behaviorGraph();
    const auto t_play      = sg.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::OnPlay});
    const auto t_tick      = sg.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::OnTick});
    const auto t_key_held  = sg.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::OnKeyHeld, .key = aru::windowing::KeyCode::W});
    const auto t_key_press = sg.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::OnKeyPressed, .key = aru::windowing::KeyCode::Space});

    const auto a_color = sg.addNode(engine::BehaviorNode{
        .kind              = engine::BehaviorNodeKind::SetColor,
        .target_entity_uid = 100u,
        .color_param       = {0.9f, 0.4f, 0.2f, 1.0f}
    });
    const auto a_rot = sg.addNode(engine::BehaviorNode{
        .kind              = engine::BehaviorNodeKind::RotateEntity,
        .target_entity_uid = 100u,
        .vec_param         = {0.0f, 1.0f, 0.0f},
        .scalar_a          = 2.0f
    });
    const auto a_move = sg.addNode(engine::BehaviorNode{
        .kind              = engine::BehaviorNodeKind::MoveEntity,
        .target_entity_uid = 100u,
        .vec_param         = {1.0f, 0.0f, 0.0f},
        .scalar_a          = 4.0f
    });
    const auto a_toggle = sg.addNode(engine::BehaviorNode{
        .kind              = engine::BehaviorNodeKind::ToggleVisible,
        .target_entity_uid = 100u
    });
    const auto a_orbit = sg.addNode(engine::BehaviorNode{
        .kind              = engine::BehaviorNodeKind::OrbitAround,
        .target_entity_uid = 100u,
        .vec_param         = {2.0f, 3.0f, -1.0f},
        .scalar_a          = 5.0f,
        .scalar_b          = 1.0f
    });
    const auto a_pulse = sg.addNode(engine::BehaviorNode{
        .kind              = engine::BehaviorNodeKind::PulseScale,
        .target_entity_uid = 100u,
        .scalar_a          = 1.0f,
        .scalar_b          = 0.5f
    });

    ARU_EXPECT(sg.connect(t_play, a_color));
    ARU_EXPECT(sg.connect(t_tick, a_rot));
    ARU_EXPECT(sg.connect(t_key_held, a_move));
    ARU_EXPECT(sg.connect(t_key_press, a_toggle));

    constexpr auto dt  = 0.5f;
    auto           inp = engine::BehaviorInputState{};

    // Step 1: justEnteredPlay = false -> OnPlay does NOT fire, only OnTick -> RotateEntity fires.
    ARU_EXPECT_EQ(engine::evaluateBehaviorStep(scene, inp, dt, 0.0f, false), uint32_t{1u});
    ARU_EXPECT(vec4ApproxEq(scene.meshRenderers().get(ent)->color, {0.1f, 0.2f, 0.3f, 1.0f}));
    ARU_EXPECT(vec3ApproxEq(scene.transforms().get(ent)->rotation_euler, {0.0f, 1.0f, 0.0f}));
    ARU_EXPECT(vec3ApproxEq(scene.transforms().get(ent)->position, {0.0f, 0.0f, 0.0f}));
    ARU_EXPECT(scene.meshRenderers().get(ent)->visible);

    // Step 2: justEnteredPlay = true + W held + Space pressed -> OnPlay, OnTick, OnKeyHeld, OnKeyPressed all fire (4 actions).
    inp.setKeyDown(aru::windowing::KeyCode::W, true);
    inp.setKeyPressed(aru::windowing::KeyCode::Space, true);
    ARU_EXPECT_EQ(engine::evaluateBehaviorStep(scene, inp, dt, 0.0f, true), uint32_t{4u});
    ARU_EXPECT(vec4ApproxEq(scene.meshRenderers().get(ent)->color, {0.9f, 0.4f, 0.2f, 1.0f}));
    ARU_EXPECT(vec4ApproxEq(scene.spriteRenderers().get(ent)->color, {0.9f, 0.4f, 0.2f, 1.0f}));
    ARU_EXPECT(vec3ApproxEq(scene.transforms().get(ent)->rotation_euler, {0.0f, 2.0f, 0.0f}));
    ARU_EXPECT(vec3ApproxEq(scene.transforms().get(ent)->position, {2.0f, 0.0f, 0.0f}));
    ARU_EXPECT(!scene.meshRenderers().get(ent)->visible);
    ARU_EXPECT(!scene.spriteRenderers().get(ent)->visible);

    // OrbitAround & PulseScale exact evaluation.
    auto       orbit_scene = engine::Scene{};
    const auto orb_ent     = orbit_scene.createEntityWithUid(200u, "Orb");
    const auto ot          = orbit_scene.behaviorGraph().addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::OnTick});
    const auto oo          = orbit_scene.behaviorGraph().addNode(engine::BehaviorNode{
        .kind              = engine::BehaviorNodeKind::OrbitAround,
        .target_entity_uid = 200u,
        .vec_param         = {2.0f, 3.0f, -1.0f},
        .scalar_a          = 5.0f,
        .scalar_b          = 1.0f
    });
    const auto op = orbit_scene.behaviorGraph().addNode(engine::BehaviorNode{
        .kind              = engine::BehaviorNodeKind::PulseScale,
        .target_entity_uid = 200u,
        .scalar_a          = 1.0f,
        .scalar_b          = 0.5f
    });
    ARU_EXPECT(orbit_scene.behaviorGraph().connect(ot, oo));
    ARU_EXPECT(orbit_scene.behaviorGraph().connect(ot, op));
    static_cast<void>(a_orbit);
    static_cast<void>(a_pulse);
    const auto elapsed = 0.25f;
    ARU_EXPECT_EQ(engine::evaluateBehaviorStep(orbit_scene, engine::BehaviorInputState{}, dt, elapsed, false), uint32_t{2u});
    const auto expected_orb_pos = math::Vec3{
        2.0f + std::cos(elapsed * 1.0f) * 5.0f,
        3.0f + 0.35f * std::sin(elapsed * 1.6f),
        -1.0f + std::sin(elapsed * 1.0f) * 5.0f
    };
    const auto expected_scale = 1.0f + 0.5f * std::sin(elapsed * 4.0f);
    ARU_EXPECT(vec3ApproxEq(orbit_scene.transforms().get(orb_ent)->position, expected_orb_pos));
    ARU_EXPECT(vec3ApproxEq(orbit_scene.transforms().get(orb_ent)->scale, {expected_scale, expected_scale, expected_scale}));

    // Disabled intermediate node cuts off traversal.
    auto       cut_scene = engine::Scene{};
    const auto cut_ent   = cut_scene.createEntityWithUid(300u, "Cut");
    ARU_EXPECT(cut_scene.addMeshRenderer(cut_ent, engine::MeshRendererComponent{.visible = true}));
    auto&      cg    = cut_scene.behaviorGraph();
    const auto c_tr  = cg.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::OnTick});
    const auto c_mid = cg.addNode(engine::BehaviorNode{
        .kind              = engine::BehaviorNodeKind::RotateEntity,
        .target_entity_uid = 300u,
        .vec_param         = {0.0f, 1.0f, 0.0f},
        .scalar_a          = 1.0f,
        .enabled           = false
    });
    const auto c_end = cg.addNode(engine::BehaviorNode{
        .kind              = engine::BehaviorNodeKind::ToggleVisible,
        .target_entity_uid = 300u
    });
    ARU_EXPECT(cg.connect(c_tr, c_mid));
    ARU_EXPECT(cg.connect(c_mid, c_end));
    ARU_EXPECT_EQ(engine::evaluateBehaviorStep(cut_scene, engine::BehaviorInputState{}, dt, 0.0f, false), uint32_t{0u});
    ARU_EXPECT(cut_scene.meshRenderers().get(cut_ent)->visible);

    // Diamond DAG executes shared sink action at most once per trigger firing.
    auto       dia_scene = engine::Scene{};
    const auto dia_ent   = dia_scene.createEntityWithUid(400u, "Dia");
    ARU_EXPECT(dia_scene.addMeshRenderer(dia_ent, engine::MeshRendererComponent{.visible = true}));
    auto&      dg       = dia_scene.behaviorGraph();
    const auto d_root   = dg.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::OnTick});
    const auto d_left   = dg.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::RotateEntity, .target_entity_uid = 400u, .vec_param = {1.0f, 0.0f, 0.0f}, .scalar_a = 1.0f});
    const auto d_right  = dg.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::RotateEntity, .target_entity_uid = 400u, .vec_param = {0.0f, 0.0f, 1.0f}, .scalar_a = 1.0f});
    const auto d_shared = dg.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::ToggleVisible, .target_entity_uid = 400u});
    ARU_EXPECT(dg.connect(d_root, d_left));
    ARU_EXPECT(dg.connect(d_root, d_right));
    ARU_EXPECT(dg.connect(d_left, d_shared));
    ARU_EXPECT(dg.connect(d_right, d_shared));
    ARU_EXPECT_EQ(engine::evaluateBehaviorStep(dia_scene, engine::BehaviorInputState{}, 1.0f, 0.0f, false), uint32_t{3u});
    // Toggled exactly once: true -> false (not twice back to true).
    ARU_EXPECT(!dia_scene.meshRenderers().get(dia_ent)->visible);

    // BehaviorInputState::clear() resets both arrays.
    inp.clear();
    ARU_EXPECT(!inp.isKeyDown(aru::windowing::KeyCode::W));
    ARU_EXPECT(!inp.isKeyPressed(aru::windowing::KeyCode::Space));

    // Verify full KeyCode round-trip (all 64 valid keys: Escape=1 .. Delete=64).
    const auto first_key = static_cast<uint32_t>(aru::windowing::KeyCode::Escape);
    const auto last_key  = static_cast<uint32_t>(aru::windowing::KeyCode::Delete);
    for (auto raw = first_key; raw <= last_key; ++raw) {
        const auto key      = static_cast<aru::windowing::KeyCode>(raw);
        const auto key_name = engine::behaviorKeyName(key);
        auto       parsed   = aru::windowing::KeyCode::Unknown;
        ARU_EXPECT(engine::tryParseBehaviorKey(key_name, parsed));
        ARU_EXPECT_EQ(parsed, key);
    }
    auto bad_key = aru::windowing::KeyCode::Space;
    ARU_EXPECT(!engine::tryParseBehaviorKey("NotAKey", bad_key));

    // Repeated evaluation reuses internal scratch buffers cleanly without corrupting state.
    auto       repeat_scene = engine::Scene{};
    const auto repeat_ent   = repeat_scene.createEntityWithUid(600u, "Repeat");
    const auto r_tick       = repeat_scene.behaviorGraph().addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::OnTick});
    const auto r_rot        = repeat_scene.behaviorGraph().addNode(engine::BehaviorNode{
        .kind              = engine::BehaviorNodeKind::RotateEntity,
        .target_entity_uid = 600u,
        .vec_param         = {0.0f, 1.0f, 0.0f},
        .scalar_a          = 1.0f
    });
    ARU_EXPECT(repeat_scene.behaviorGraph().connect(r_tick, r_rot));
    for (auto tick = uint32_t{0u}; tick < 5u; ++tick) {
        ARU_EXPECT_EQ(engine::evaluateBehaviorStep(repeat_scene, engine::BehaviorInputState{}, 0.2f, static_cast<float>(tick) * 0.2f, false), uint32_t{1u});
    }
    ARU_EXPECT(vec3ApproxEq(repeat_scene.transforms().get(repeat_ent)->rotation_euler, {0.0f, 1.0f, 0.0f}));

    // seedDefaultShowcaseScene() seeds 7 behavior nodes and 4 edges.
    engine::Scene showcase{};
    engine::seedDefaultShowcaseScene(showcase);
    ARU_EXPECT_EQ(showcase.entityCount(), static_cast<size_t>(6u));
    ARU_EXPECT_EQ(showcase.behaviorGraph().nodeCount(), static_cast<size_t>(7u));
    ARU_EXPECT_EQ(showcase.behaviorGraph().edgeCount(), static_cast<size_t>(4u));
}

ARU_TEST("engine.Arucsn behavior round-trip and Phase 7A backward compat") {
    engine::Scene srcScene{};
    engine::seedDefaultShowcaseScene(srcScene);
    ARU_EXPECT_EQ(srcScene.behaviorGraph().nodeCount(), static_cast<size_t>(7u));
    ARU_EXPECT_EQ(srcScene.behaviorGraph().edgeCount(), static_cast<size_t>(4u));

    // Customize one seeded node to exercise non-default color_param/enabled/scalar_b/editor_position.
    if (auto* first_node = srcScene.behaviorGraph().findNode(1u)) {
        first_node->color_param     = {0.25f, 0.50f, 0.75f, 0.90f};
        first_node->scalar_b        = 1.625f;
        first_node->editor_position = {33.5f, 44.25f};
        first_node->enabled         = false;
    }

    const auto text = engine::serializeSceneToArucsn(srcScene, "BehaviorRT");
    ARU_EXPECT(text.find("[behavior_node ") != std::string::npos);
    ARU_EXPECT(text.find("[behavior_edge]") != std::string::npos);

    auto       dst_scene = engine::Scene{};
    auto       dst_name  = std::string{};
    const auto rt_res    = engine::deserializeSceneFromArucsn(text, dst_scene, &dst_name);
    ARU_EXPECT(rt_res.has_value());
    if (rt_res.has_value()) {
        ARU_EXPECT_EQ(dst_name, std::string{"BehaviorRT"});
        ARU_EXPECT_EQ(dst_scene.entityCount(), srcScene.entityCount());
        ARU_EXPECT_EQ(dst_scene.behaviorGraph().nodeCount(), static_cast<size_t>(7u));
        ARU_EXPECT_EQ(dst_scene.behaviorGraph().edgeCount(), static_cast<size_t>(4u));

        for (const auto& src_node : srcScene.behaviorGraph().nodes()) {
            const auto* dst_node = dst_scene.behaviorGraph().findNode(src_node.id);
            ARU_EXPECT(dst_node != nullptr);
            if (dst_node == nullptr) {
                continue;
            }
            ARU_EXPECT_EQ(dst_node->kind, src_node.kind);
            ARU_EXPECT_EQ(dst_node->target_entity_uid, src_node.target_entity_uid);
            ARU_EXPECT_EQ(dst_node->key, src_node.key);
            ARU_EXPECT(vec3ApproxEq(dst_node->vec_param, src_node.vec_param));
            ARU_EXPECT(vec4ApproxEq(dst_node->color_param, src_node.color_param));
            ARU_EXPECT(approxEq(dst_node->scalar_a, src_node.scalar_a));
            ARU_EXPECT(approxEq(dst_node->scalar_b, src_node.scalar_b));
            ARU_EXPECT(vec2ApproxEq(dst_node->editor_position, src_node.editor_position));
            ARU_EXPECT_EQ(dst_node->enabled, src_node.enabled);
        }

        const auto src_edges = srcScene.behaviorGraph().edges();
        const auto dst_edges = dst_scene.behaviorGraph().edges();
        ARU_EXPECT_EQ(dst_edges.size(), src_edges.size());
        for (auto i = size_t{0u}; i < src_edges.size() && i < dst_edges.size(); ++i) {
            ARU_EXPECT(dst_edges[i] == src_edges[i]);
        }
    }

    // Phase 7A backward compatibility (no [behavior_node] / [behavior_edge] sections).
    constexpr std::string_view phase7aText =
        "ARUCSN 1\n"
        "[scene]\n"
        "name = LegacyPhase7A\n"
        "\n"
        "[entity 1]\n"
        "name = LegacyCube\n"
        "parent = 0\n"
        "transform.pos = 1.25, -0.5, 2.75\n"
        "transform.rot = 0, 0.5, 0\n"
        "transform.scale = 1, 1, 1\n"
        "mesh.kind = Cube\n";

    engine::Scene legacyScene{};
    std::string   legacyName{};
    const auto    legacyRes = engine::deserializeSceneFromArucsn(phase7aText, legacyScene, &legacyName);
    ARU_EXPECT(legacyRes.has_value());
    if (legacyRes.has_value()) {
        ARU_EXPECT_EQ(legacyName, std::string{"LegacyPhase7A"});
        ARU_EXPECT_EQ(legacyScene.entityCount(), static_cast<size_t>(1u));
        ARU_EXPECT_EQ(legacyScene.behaviorGraph().nodeCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(legacyScene.behaviorGraph().edgeCount(), static_cast<size_t>(0u));
        const engine::EntityId cube = legacyScene.findEntityByName("LegacyCube");
        ARU_EXPECT(cube.isValid());
        if (cube.isValid()) {
            ARU_EXPECT(vec3ApproxEq(legacyScene.transforms().get(cube)->position, {1.25f, -0.5f, 2.75f}));
        }
    }

    // Locale-independent std::from_chars float parsing (dot decimal and scientific notation).
    constexpr std::string_view sciFloatText =
        "ARUCSN 1\n"
        "[scene]\n"
        "name = SciFloats\n"
        "[behavior_node 1]\n"
        "kind = RotateEntity\n"
        "scalarA = 1.5e-2\n"
        "scalarB = -2.25e+1\n"
        "pos = 10.5, 20.25\n";
    engine::Scene sciScene{};
    ARU_EXPECT(engine::deserializeSceneFromArucsn(sciFloatText, sciScene, nullptr).has_value());
    const auto* sci_node = sciScene.behaviorGraph().findNode(1u);
    ARU_EXPECT(sci_node != nullptr);
    if (sci_node != nullptr) {
        ARU_EXPECT(approxEq(sci_node->scalar_a, 0.015f));
        ARU_EXPECT(approxEq(sci_node->scalar_b, -22.5f));
        ARU_EXPECT(vec2ApproxEq(sci_node->editor_position, {10.5f, 20.25f}));
    }

    // Malformed behavior inputs must return InvalidArgument and MUST NOT mutate outScene.
    engine::Scene          guarded{};
    const engine::EntityId sentinel = guarded.createEntityWithUid(77u, "Sentinel");
    static_cast<void>(guarded.behaviorGraph().addNodeWithId(5u, engine::BehaviorNode{.kind = engine::BehaviorNodeKind::OnTick}));
    std::string guardedName = "KeepMe";
    static_cast<void>(sentinel);

    const auto expectRejectedNoMutate = [&aruTestCtx, &guarded, &guardedName](std::string_view badText) {
        const auto res = engine::deserializeSceneFromArucsn(badText, guarded, &guardedName);
        ARU_EXPECT(!res.has_value());
        if (!res.has_value()) {
            ARU_EXPECT_EQ(res.error().code, base::ErrorCode::InvalidArgument);
        }
        ARU_EXPECT_EQ(guardedName, std::string{"KeepMe"});
        ARU_EXPECT_EQ(guarded.entityCount(), static_cast<size_t>(1u));
        ARU_EXPECT(guarded.findEntityByUid(77u).isValid());
        ARU_EXPECT_EQ(guarded.behaviorGraph().nodeCount(), static_cast<size_t>(1u));
        ARU_EXPECT(guarded.behaviorGraph().findNode(5u) != nullptr);
    };

    // Non-finite floats & comma decimal rejected.
    expectRejectedNoMutate("ARUCSN 1\n[behavior_node 1]\nkind = RotateEntity\nscalarA = nan\n");
    expectRejectedNoMutate("ARUCSN 1\n[behavior_node 1]\nkind = RotateEntity\nscalarA = inf\n");
    expectRejectedNoMutate("ARUCSN 1\n[behavior_node 1]\nkind = RotateEntity\nscalarA = -inf\n");
    expectRejectedNoMutate("ARUCSN 1\n[behavior_node 1]\nkind = RotateEntity\nscalarA = 1,5\n");
    // Duplicate behavior node ID rejected.
    expectRejectedNoMutate("ARUCSN 1\n[behavior_node 1]\nkind = OnTick\n[behavior_node 1]\nkind = OnPlay\n");
    // Missing edge endpoint rejected.
    expectRejectedNoMutate("ARUCSN 1\n[behavior_node 1]\nkind = OnTick\n[behavior_edge]\nfrom = 1\nto = 99\n");
    // Incomplete edge section rejected.
    expectRejectedNoMutate("ARUCSN 1\n[behavior_node 1]\nkind = OnTick\n[behavior_edge]\nfrom = 1\n");
    // Cyclic behavior edges rejected.
    expectRejectedNoMutate(
        "ARUCSN 1\n"
        "[behavior_node 1]\nkind = OnTick\n"
        "[behavior_node 2]\nkind = RotateEntity\n"
        "[behavior_edge]\nfrom = 1\nto = 2\n"
        "[behavior_edge]\nfrom = 2\nto = 1\n"
    );
}

ARU_TEST("engine.BehaviorInputState latchFromInputState and clearPressed") {
    aru::windowing::InputState input{};
    engine::BehaviorInputState latch{};

    // Frame 1: Space pressed during a 0-substep frame -> edge is latched.
    input.beginFrame();
    input.applyEvent(aru::windowing::Event{
        .type = aru::windowing::EventType::KeyDown,
        .key  = aru::windowing::KeyCode::Space
    });
    latch.latchFromInputState(input);
    ARU_EXPECT(latch.isKeyPressed(aru::windowing::KeyCode::Space));
    ARU_EXPECT(latch.isKeyDown(aru::windowing::KeyCode::Space));

    // Frame 2: Empty 0-substep frame -> InputState clears its one-frame press, latch retains it.
    input.beginFrame();
    latch.latchFromInputState(input);
    ARU_EXPECT(!input.isKeyPressed(aru::windowing::KeyCode::Space));
    ARU_EXPECT(latch.isKeyPressed(aru::windowing::KeyCode::Space));
    ARU_EXPECT(latch.isKeyDown(aru::windowing::KeyCode::Space));

    // Build OnKeyPressed(Space) -> ToggleVisible graph and run a 3-substep frame.
    engine::Scene          scene{};
    const engine::EntityId ent = scene.createEntityWithUid(500u, "LatchActor");
    ARU_EXPECT(scene.addMeshRenderer(ent, engine::MeshRendererComponent{.visible = true}));
    auto&          graph     = scene.behaviorGraph();
    const uint32_t trigSpace = graph.addNode(engine::BehaviorNode{
        .kind = engine::BehaviorNodeKind::OnKeyPressed,
        .key  = aru::windowing::KeyCode::Space
    });
    const auto act_toggle = graph.addNode(engine::BehaviorNode{
        .kind              = engine::BehaviorNodeKind::ToggleVisible,
        .target_entity_uid = 500u
    });
    ARU_EXPECT(graph.connect(trigSpace, act_toggle));

    uint32_t totalFired = 0u;
    for (uint32_t substep = 0u; substep < 3u; ++substep) {
        totalFired += engine::evaluateBehaviorStep(scene, latch, 1.0f / 60.0f, 0.0f, false);
        latch.clearPressed();
    }
    ARU_EXPECT_EQ(totalFired, uint32_t{1u});
    ARU_EXPECT(!scene.meshRenderers().get(ent)->visible);
    ARU_EXPECT(!latch.isKeyPressed(aru::windowing::KeyCode::Space));
    ARU_EXPECT(latch.isKeyDown(aru::windowing::KeyCode::Space));

    // Held key tracking for W: stays down across empty frames, clears cleanly on KeyUp.
    input.beginFrame();
    input.applyEvent(aru::windowing::Event{
        .type = aru::windowing::EventType::KeyDown,
        .key  = aru::windowing::KeyCode::W
    });
    latch.latchFromInputState(input);
    ARU_EXPECT(latch.isKeyDown(aru::windowing::KeyCode::W));
    ARU_EXPECT(latch.isKeyPressed(aru::windowing::KeyCode::W));

    input.beginFrame();
    latch.clearPressed();
    latch.latchFromInputState(input);
    ARU_EXPECT(latch.isKeyDown(aru::windowing::KeyCode::W));
    ARU_EXPECT(!latch.isKeyPressed(aru::windowing::KeyCode::W));

    input.beginFrame();
    input.applyEvent(aru::windowing::Event{
        .type = aru::windowing::EventType::KeyUp,
        .key  = aru::windowing::KeyCode::W
    });
    latch.latchFromInputState(input);
    ARU_EXPECT(!latch.isKeyDown(aru::windowing::KeyCode::W));
    ARU_EXPECT(!latch.isKeyPressed(aru::windowing::KeyCode::W));

    // Space KeyUp also clears held state cleanly.
    input.beginFrame();
    input.applyEvent(aru::windowing::Event{
        .type = aru::windowing::EventType::KeyUp,
        .key  = aru::windowing::KeyCode::Space
    });
    latch.latchFromInputState(input);
    ARU_EXPECT(!latch.isKeyDown(aru::windowing::KeyCode::Space));
}

ARU_TEST("engine.BehaviorGraph Paket C nodes, chaining, and dangling targets") {
    // 1. Exhaustive round-trip of all 16 BehaviorNodeKind values (0..15).
    for (auto raw = uint32_t{0u}; raw <= 15u; ++raw) {
        const auto kind      = static_cast<engine::BehaviorNodeKind>(raw);
        const auto kind_name = engine::behaviorNodeKindName(kind);
        auto       parsed    = engine::BehaviorNodeKind::OnTick;
        ARU_EXPECT(engine::tryParseBehaviorNodeKind(kind_name, parsed));
        ARU_EXPECT_EQ(parsed, kind);

        const auto expect_trigger = (kind == engine::BehaviorNodeKind::OnPlay ||
                                     kind == engine::BehaviorNodeKind::OnTick ||
                                     kind == engine::BehaviorNodeKind::OnKeyHeld ||
                                     kind == engine::BehaviorNodeKind::OnKeyPressed ||
                                     kind == engine::BehaviorNodeKind::OnTimer);
        ARU_EXPECT_EQ(engine::isBehaviorTrigger(kind), expect_trigger);
    }
    auto bad_kind = engine::BehaviorNodeKind::OnPlay;
    ARU_EXPECT(!engine::tryParseBehaviorNodeKind("UnknownNodeKind", bad_kind));

    // 2. OnTimer trigger behavior (no delay, with delay, 60 Hz accumulation, edge guards).
    {
        auto       scene = engine::Scene{};
        const auto ent   = scene.createEntityWithUid(100u, "TimerActor");
        auto&      graph = scene.behaviorGraph();
        const auto trig  = graph.addNode(engine::BehaviorNode{
            .kind     = engine::BehaviorNodeKind::OnTimer,
            .scalar_a = 0.5f,
            .scalar_b = 0.0f
        });
        const auto act = graph.addNode(engine::BehaviorNode{
            .kind              = engine::BehaviorNodeKind::MoveEntity,
            .target_entity_uid = 100u,
            .vec_param         = {1.0f, 0.0f, 0.0f},
            .scalar_a          = 4.0f
        });
        ARU_EXPECT(graph.connect(trig, act));

        const auto inp      = engine::BehaviorInputState{};
        const auto fired_25 = engine::evaluateBehaviorStep(scene, inp, 0.25f, 0.25f, false);
        const auto fired_50 = engine::evaluateBehaviorStep(scene, inp, 0.25f, 0.50f, false);
        const auto fired_75 = engine::evaluateBehaviorStep(scene, inp, 0.25f, 0.75f, false);
        const auto fired_10 = engine::evaluateBehaviorStep(scene, inp, 0.25f, 1.00f, false);
        const auto fired_12 = engine::evaluateBehaviorStep(scene, inp, 0.25f, 1.25f, false);
        ARU_EXPECT_EQ(fired_25, uint32_t{0u});
        ARU_EXPECT_EQ(fired_50, uint32_t{1u});
        ARU_EXPECT_EQ(fired_75, uint32_t{0u});
        ARU_EXPECT_EQ(fired_10, uint32_t{1u});
        ARU_EXPECT_EQ(fired_12, uint32_t{0u});
        ARU_EXPECT(vec3ApproxEq(scene.transforms().get(ent)->position, {2.0f, 0.0f, 0.0f}));

        // Delay = 0.5s, interval = 0.5s -> fires at 0.50 and 1.00 only.
        auto* trig_node    = graph.findNode(trig);
        trig_node->scalar_b = 0.5f;
        ARU_EXPECT_EQ(engine::evaluateBehaviorStep(scene, inp, 0.25f, 0.25f, false), uint32_t{0u});
        ARU_EXPECT_EQ(engine::evaluateBehaviorStep(scene, inp, 0.25f, 0.50f, false), uint32_t{1u});
        ARU_EXPECT_EQ(engine::evaluateBehaviorStep(scene, inp, 0.25f, 0.75f, false), uint32_t{0u});
        ARU_EXPECT_EQ(engine::evaluateBehaviorStep(scene, inp, 0.25f, 1.00f, false), uint32_t{1u});

        // Edge guards: dt == 0, interval <= 0, NaN interval.
        trig_node->scalar_b = 0.0f;
        ARU_EXPECT_EQ(engine::evaluateBehaviorStep(scene, inp, 0.0f, 0.50f, false), uint32_t{0u});
        trig_node->scalar_a = 0.0f;
        ARU_EXPECT_EQ(engine::evaluateBehaviorStep(scene, inp, 0.25f, 0.50f, false), uint32_t{0u});
        trig_node->scalar_a = -1.0f;
        ARU_EXPECT_EQ(engine::evaluateBehaviorStep(scene, inp, 0.25f, 0.50f, false), uint32_t{0u});
        trig_node->scalar_a = std::numeric_limits<float>::quiet_NaN();
        ARU_EXPECT_EQ(engine::evaluateBehaviorStep(scene, inp, 0.25f, 0.50f, false), uint32_t{0u});
    }

    // 60 Hz float accumulation test: interval = 1.0s over 120 steps fires exactly 2 times.
    {
        auto       scene = engine::Scene{};
        static_cast<void>(scene.createEntityWithUid(101u, "Timer60Hz"));
        auto&      graph = scene.behaviorGraph();
        const auto trig  = graph.addNode(engine::BehaviorNode{
            .kind     = engine::BehaviorNodeKind::OnTimer,
            .scalar_a = 1.0f,
            .scalar_b = 0.0f
        });
        const auto act = graph.addNode(engine::BehaviorNode{
            .kind              = engine::BehaviorNodeKind::MoveEntity,
            .target_entity_uid = 101u,
            .vec_param         = {1.0f, 0.0f, 0.0f},
            .scalar_a          = 1.0f
        });
        ARU_EXPECT(graph.connect(trig, act));

        constexpr auto dt       = 1.0f / 60.0f;
        auto           elapsed  = 0.0f;
        auto           fires    = uint32_t{0u};
        const auto     inp      = engine::BehaviorInputState{};
        for (auto step = uint32_t{0u}; step < 120u; ++step) {
            elapsed += dt;
            fires += engine::evaluateBehaviorStep(scene, inp, dt, elapsed, false);
        }
        ARU_EXPECT_EQ(fires, uint32_t{2u});
    }

    // 3. New actions: SetPosition, SetRotation, SetScale, SetVisible, SetLightIntensity.
    {
        auto       scene     = engine::Scene{};
        const auto actor     = scene.createEntityWithUid(200u, "ActionActor");
        const auto light_ent = scene.createEntityWithUid(201u, "ActionLight");
        ARU_EXPECT(scene.addMeshRenderer(actor, engine::MeshRendererComponent{.visible = true}));
        ARU_EXPECT(scene.addSpriteRenderer(actor, engine::SpriteRendererComponent{.visible = true}));
        ARU_EXPECT(scene.addLight(light_ent, engine::LightComponent{.intensity = 1.0f}));

        auto&      graph    = scene.behaviorGraph();
        const auto trig     = graph.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::OnTick});
        const auto a_pos    = graph.addNode(engine::BehaviorNode{
            .kind              = engine::BehaviorNodeKind::SetPosition,
            .target_entity_uid = 200u,
            .vec_param         = {3.0f, -2.0f, 5.5f}
        });
        const auto a_rot = graph.addNode(engine::BehaviorNode{
            .kind              = engine::BehaviorNodeKind::SetRotation,
            .target_entity_uid = 200u,
            .vec_param         = {0.25f, 1.5f, -0.5f}
        });
        const auto a_scale = graph.addNode(engine::BehaviorNode{
            .kind              = engine::BehaviorNodeKind::SetScale,
            .target_entity_uid = 200u,
            .vec_param         = {0.0f, -3.0f, 2.5f}
        });
        const auto a_vis = graph.addNode(engine::BehaviorNode{
            .kind              = engine::BehaviorNodeKind::SetVisible,
            .target_entity_uid = 200u,
            .scalar_a          = 0.0f
        });
        const auto a_light = graph.addNode(engine::BehaviorNode{
            .kind              = engine::BehaviorNodeKind::SetLightIntensity,
            .target_entity_uid = 201u,
            .scalar_a          = 2.75f
        });
        ARU_EXPECT(graph.connect(trig, a_pos));
        ARU_EXPECT(graph.connect(trig, a_rot));
        ARU_EXPECT(graph.connect(trig, a_scale));
        ARU_EXPECT(graph.connect(trig, a_vis));
        ARU_EXPECT(graph.connect(trig, a_light));

        const auto inp = engine::BehaviorInputState{};
        ARU_EXPECT_EQ(engine::evaluateBehaviorStep(scene, inp, 1.0f / 60.0f, 0.1f, false), uint32_t{5u});
        ARU_EXPECT(vec3ApproxEq(scene.transforms().get(actor)->position, {3.0f, -2.0f, 5.5f}));
        ARU_EXPECT(vec3ApproxEq(scene.transforms().get(actor)->rotation_euler, {0.25f, 1.5f, -0.5f}));
        ARU_EXPECT(vec3ApproxEq(scene.transforms().get(actor)->scale, {0.001f, 0.001f, 2.5f}));
        ARU_EXPECT(!scene.meshRenderers().get(actor)->visible);
        ARU_EXPECT(!scene.spriteRenderers().get(actor)->visible);
        ARU_EXPECT(approxEq(scene.lights().get(light_ent)->intensity, 2.75f));

        // Flip SetVisible back on and verify negative light intensity clamps to 0.0f.
        graph.findNode(a_vis)->scalar_a   = 1.0f;
        graph.findNode(a_light)->scalar_a = -4.0f;
        ARU_EXPECT_EQ(engine::evaluateBehaviorStep(scene, inp, 1.0f / 60.0f, 0.2f, false), uint32_t{5u});
        ARU_EXPECT(scene.meshRenderers().get(actor)->visible);
        ARU_EXPECT(scene.spriteRenderers().get(actor)->visible);
        ARU_EXPECT(approxEq(scene.lights().get(light_ent)->intensity, 0.0f));

        // SetLightIntensity returns false when target has no LightComponent.
        auto       no_light_scene = engine::Scene{};
        static_cast<void>(no_light_scene.createEntityWithUid(202u, "NoLight"));
        const auto nl_trig = no_light_scene.behaviorGraph().addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::OnTick});
        const auto nl_act  = no_light_scene.behaviorGraph().addNode(engine::BehaviorNode{
            .kind              = engine::BehaviorNodeKind::SetLightIntensity,
            .target_entity_uid = 202u,
            .scalar_a          = 1.5f
        });
        ARU_EXPECT(no_light_scene.behaviorGraph().connect(nl_trig, nl_act));
        ARU_EXPECT_EQ(engine::evaluateBehaviorStep(no_light_scene, inp, 1.0f / 60.0f, 0.1f, false), uint32_t{0u});
    }

    // 4. Short-circuit failed action chain.
    {
        auto       scene = engine::Scene{};
        const auto actor = scene.createEntityWithUid(300u, "ChainActor");
        ARU_EXPECT(scene.addMeshRenderer(actor, engine::MeshRendererComponent{.visible = true}));
        auto&      graph  = scene.behaviorGraph();
        const auto trig   = graph.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::OnTick});
        const auto a_fail = graph.addNode(engine::BehaviorNode{
            .kind              = engine::BehaviorNodeKind::SetLightIntensity,
            .target_entity_uid = 300u, // no LightComponent -> returns false
            .scalar_a          = 2.0f
        });
        const auto a_down = graph.addNode(engine::BehaviorNode{
            .kind              = engine::BehaviorNodeKind::ToggleVisible,
            .target_entity_uid = 300u
        });
        ARU_EXPECT(graph.connect(trig, a_fail));
        ARU_EXPECT(graph.connect(a_fail, a_down));

        ARU_EXPECT_EQ(engine::evaluateBehaviorStep(scene, engine::BehaviorInputState{}, 1.0f / 60.0f, 0.1f, false), uint32_t{0u});
        ARU_EXPECT(scene.meshRenderers().get(actor)->visible);
    }

    // 5. Multi-trigger deduplication per tick.
    {
        auto       scene = engine::Scene{};
        const auto actor = scene.createEntityWithUid(400u, "DedupActor");
        ARU_EXPECT(scene.addMeshRenderer(actor, engine::MeshRendererComponent{.visible = true}));
        auto&      graph    = scene.behaviorGraph();
        const auto t_play   = graph.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::OnPlay});
        const auto t_tick   = graph.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::OnTick});
        const auto a_toggle = graph.addNode(engine::BehaviorNode{
            .kind              = engine::BehaviorNodeKind::ToggleVisible,
            .target_entity_uid = 400u
        });
        ARU_EXPECT(graph.connect(t_play, a_toggle));
        ARU_EXPECT(graph.connect(t_tick, a_toggle));

        ARU_EXPECT_EQ(engine::evaluateBehaviorStep(scene, engine::BehaviorInputState{}, 1.0f / 60.0f, 0.1f, true), uint32_t{1u});
        ARU_EXPECT(!scene.meshRenderers().get(actor)->visible);
    }

    // 6. ARUCSN round-trip for all 6 new BehaviorNodeKind values.
    {
        auto       src   = engine::Scene{};
        static_cast<void>(src.createEntityWithUid(500u, "RtActor"));
        auto&      graph = src.behaviorGraph();
        const auto n10   = graph.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::OnTimer, .scalar_a = 0.75f, .scalar_b = 0.25f});
        const auto n11   = graph.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::SetPosition, .target_entity_uid = 500u, .vec_param = {1.0f, 2.0f, 3.0f}});
        const auto n12   = graph.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::SetRotation, .target_entity_uid = 500u, .vec_param = {0.1f, 0.2f, 0.3f}});
        const auto n13   = graph.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::SetScale, .target_entity_uid = 500u, .vec_param = {2.0f, 3.0f, 4.0f}});
        const auto n14   = graph.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::SetVisible, .target_entity_uid = 500u, .scalar_a = 0.0f});
        const auto n15   = graph.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::SetLightIntensity, .target_entity_uid = 500u, .scalar_a = 3.5f});
        ARU_EXPECT(graph.connect(n10, n11));
        ARU_EXPECT(graph.connect(n11, n12));
        ARU_EXPECT(graph.connect(n12, n13));
        ARU_EXPECT(graph.connect(n13, n14));
        ARU_EXPECT(graph.connect(n14, n15));

        const auto text = engine::serializeSceneToArucsn(src, "PaketCRT");
        auto       dst  = engine::Scene{};
        const auto res  = engine::deserializeSceneFromArucsn(text, dst, nullptr);
        ARU_EXPECT(res.has_value());
        if (res.has_value()) {
            ARU_EXPECT_EQ(dst.behaviorGraph().nodeCount(), static_cast<size_t>(6u));
            ARU_EXPECT_EQ(dst.behaviorGraph().edgeCount(), static_cast<size_t>(5u));
            ARU_EXPECT_EQ(dst.behaviorGraph().findNode(n10)->kind, engine::BehaviorNodeKind::OnTimer);
            ARU_EXPECT_EQ(dst.behaviorGraph().findNode(n11)->kind, engine::BehaviorNodeKind::SetPosition);
            ARU_EXPECT_EQ(dst.behaviorGraph().findNode(n12)->kind, engine::BehaviorNodeKind::SetRotation);
            ARU_EXPECT_EQ(dst.behaviorGraph().findNode(n13)->kind, engine::BehaviorNodeKind::SetScale);
            ARU_EXPECT_EQ(dst.behaviorGraph().findNode(n14)->kind, engine::BehaviorNodeKind::SetVisible);
            ARU_EXPECT_EQ(dst.behaviorGraph().findNode(n15)->kind, engine::BehaviorNodeKind::SetLightIntensity);
            ARU_EXPECT(approxEq(dst.behaviorGraph().findNode(n10)->scalar_a, 0.75f));
            ARU_EXPECT(approxEq(dst.behaviorGraph().findNode(n10)->scalar_b, 0.25f));
            ARU_EXPECT(approxEq(dst.behaviorGraph().findNode(n15)->scalar_a, 3.5f));
        }
    }

    // 7. Dangling target helpers (non-destructive destroyEntity + explicit clear).
    {
        auto       scene    = engine::Scene{};
        const auto entity_a = scene.createEntityWithUid(10u, "A");
        static_cast<void>(scene.createEntityWithUid(20u, "B"));
        auto&      graph      = scene.behaviorGraph();
        static_cast<void>(graph.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::OnTick, .target_entity_uid = 999u})); // trigger ignored
        const auto act_a      = graph.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::SetPosition, .target_entity_uid = 10u});
        const auto act_b      = graph.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::SetPosition, .target_entity_uid = 20u});
        static_cast<void>(graph.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::SetPosition, .target_entity_uid = 0u})); // unassigned ignored

        ARU_EXPECT_EQ(engine::countDanglingBehaviorTargets(scene), static_cast<size_t>(0u));
        ARU_EXPECT(scene.destroyEntity(entity_a));
        ARU_EXPECT_EQ(engine::countDanglingBehaviorTargets(scene), static_cast<size_t>(1u));
        ARU_EXPECT_EQ(graph.findNode(act_a)->target_entity_uid, uint64_t{10u});

        ARU_EXPECT_EQ(engine::clearDanglingBehaviorTargets(scene), static_cast<size_t>(1u));
        ARU_EXPECT_EQ(graph.findNode(act_a)->target_entity_uid, uint64_t{0u});
        ARU_EXPECT_EQ(graph.findNode(act_b)->target_entity_uid, uint64_t{20u});
        ARU_EXPECT_EQ(engine::countDanglingBehaviorTargets(scene), static_cast<size_t>(0u));
    }
}

ARU_TEST("engine.Scene ECS 2.0 custom components, lifecycle, and multi-component forEach") {
    struct TestHealth {
        int32_t hp{100};
        int32_t max_hp{100};
    };

    struct TestVelocity {
        float vx{0.0f};
        float vy{0.0f};
    };

    struct TestUnregisteredTag {};

    struct TestTrackedResource {
        int32_t* live_count{nullptr};

        explicit TestTrackedResource(int32_t* in_live_count) noexcept
            : live_count(in_live_count) {
            if (live_count != nullptr) {
                ++(*live_count);
            }
        }
        TestTrackedResource(const TestTrackedResource& other) noexcept
            : live_count(other.live_count) {
            if (live_count != nullptr) {
                ++(*live_count);
            }
        }
        TestTrackedResource& operator=(const TestTrackedResource& other) noexcept {
            if (this != &other) {
                if (live_count != nullptr) {
                    --(*live_count);
                }
                live_count = other.live_count;
                if (live_count != nullptr) {
                    ++(*live_count);
                }
            }
            return *this;
        }
        TestTrackedResource(TestTrackedResource&& other) noexcept
            : live_count(std::exchange(other.live_count, nullptr)) {}
        TestTrackedResource& operator=(TestTrackedResource&& other) noexcept {
            if (this != &other) {
                if (live_count != nullptr) {
                    --(*live_count);
                }
                live_count = std::exchange(other.live_count, nullptr);
            }
            return *this;
        }
        ~TestTrackedResource() noexcept {
            if (live_count != nullptr) {
                --(*live_count);
            }
        }
    };

    // 1. Custom component CRUD & non-allocating queries before registration.
    {
        auto       scene = engine::Scene{};
        const auto ent   = scene.createEntity("Hero");

        ARU_EXPECT_EQ(scene.customPoolCount(), static_cast<size_t>(0u));
        ARU_EXPECT(scene.tryPool<TestHealth>() == nullptr);
        ARU_EXPECT(!scene.has<TestHealth>(ent));
        ARU_EXPECT(scene.get<TestHealth>(ent) == nullptr);
        ARU_EXPECT(!scene.remove<TestHealth>(ent));
        ARU_EXPECT_EQ(scene.customPoolCount(), static_cast<size_t>(0u));

        auto* health = scene.emplace<TestHealth>(ent, TestHealth{.hp = 75, .max_hp = 100});
        ARU_EXPECT(health != nullptr);
        ARU_EXPECT_EQ(scene.customPoolCount(), static_cast<size_t>(1u));
        ARU_EXPECT(scene.has<TestHealth>(ent));
        ARU_EXPECT_EQ(scene.get<TestHealth>(ent)->hp, int32_t{75});

        // Overwrite via second emplace.
        health = scene.emplace<TestHealth>(ent, TestHealth{.hp = 40, .max_hp = 120});
        ARU_EXPECT(health != nullptr && health->hp == 40 && health->max_hp == 120);

        // Multi-arg in-place emplace.
        auto* vel = scene.emplace<TestVelocity>(ent, 1.5f, -2.0f);
        ARU_EXPECT(vel != nullptr && approxEq(vel->vx, 1.5f) && approxEq(vel->vy, -2.0f));
        ARU_EXPECT_EQ(scene.customPoolCount(), static_cast<size_t>(2u));

        // Const get check.
        const auto& const_scene = scene;
        ARU_EXPECT(const_scene.get<TestHealth>(ent) != nullptr);
        ARU_EXPECT_EQ(const_scene.get<TestHealth>(ent)->max_hp, int32_t{120});

        // Remove custom component.
        ARU_EXPECT(scene.remove<TestHealth>(ent));
        ARU_EXPECT(!scene.has<TestHealth>(ent));
        ARU_EXPECT(scene.get<TestHealth>(ent) == nullptr);
        ARU_EXPECT(!scene.remove<TestHealth>(ent));

        // Rejection on invalid and stale EntityId.
        const auto invalid_id = engine::EntityId{};
        ARU_EXPECT(scene.emplace<TestHealth>(invalid_id, TestHealth{.hp = 1, .max_hp = 1}) == nullptr);
        ARU_EXPECT(!scene.has<TestVelocity>(invalid_id));
        ARU_EXPECT(scene.get<TestVelocity>(invalid_id) == nullptr);
        ARU_EXPECT(!scene.remove<TestVelocity>(invalid_id));

        ARU_EXPECT(scene.destroyEntity(ent));
        ARU_EXPECT(scene.emplace<TestHealth>(ent, TestHealth{.hp = 1, .max_hp = 1}) == nullptr);
        ARU_EXPECT(!scene.has<TestVelocity>(ent));
        ARU_EXPECT(scene.get<TestVelocity>(ent) == nullptr);
        ARU_EXPECT(!scene.remove<TestVelocity>(ent));
    }

    // 2. Lifecycle & zero-leak verification (destroyEntity, swap, move ctor/assign, clear).
    auto live_count = int32_t{0};
    {
        auto       scene_a = engine::Scene{};
        const auto ea1     = scene_a.createEntity("A1");
        const auto ea2     = scene_a.createEntity("A2");
        ARU_EXPECT(scene_a.emplace<TestTrackedResource>(ea1, &live_count) != nullptr);
        ARU_EXPECT(scene_a.emplace<TestTrackedResource>(ea2, &live_count) != nullptr);
        ARU_EXPECT_EQ(live_count, int32_t{2});

        ARU_EXPECT(scene_a.destroyEntity(ea1));
        ARU_EXPECT_EQ(live_count, int32_t{1});

        auto       scene_b = engine::Scene{};
        const auto eb1     = scene_b.createEntity("B1");
        ARU_EXPECT(scene_b.emplace<TestTrackedResource>(eb1, &live_count) != nullptr);
        ARU_EXPECT_EQ(live_count, int32_t{2});

        scene_a.swap(scene_b);
        ARU_EXPECT(scene_a.has<TestTrackedResource>(eb1));
        ARU_EXPECT(scene_b.has<TestTrackedResource>(ea2));
        ARU_EXPECT_EQ(live_count, int32_t{2});

        auto scene_c = engine::Scene{std::move(scene_a)};
        ARU_EXPECT(scene_c.has<TestTrackedResource>(eb1));
        ARU_EXPECT_EQ(live_count, int32_t{2});

        auto scene_d = engine::Scene{};
        scene_d      = std::move(scene_c);
        ARU_EXPECT(scene_d.has<TestTrackedResource>(eb1));
        ARU_EXPECT_EQ(live_count, int32_t{2});

        scene_d.clear();
        ARU_EXPECT_EQ(live_count, int32_t{1});
        ARU_EXPECT_EQ(scene_d.customPoolCount(), static_cast<size_t>(0u));

        // Emplace after clear works cleanly.
        const auto ed1 = scene_d.createEntity("D1");
        ARU_EXPECT(scene_d.emplace<TestTrackedResource>(ed1, &live_count) != nullptr);
        ARU_EXPECT_EQ(live_count, int32_t{2});

        scene_b.clear();
        scene_d.clear();
        ARU_EXPECT_EQ(live_count, int32_t{0});
        ARU_EXPECT_EQ(scene_b.customPoolCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(scene_d.customPoolCount(), static_cast<size_t>(0u));
    }
    ARU_EXPECT_EQ(live_count, int32_t{0});

    // 3. Uniform generic API on built-in components (0 custom pools allocated).
    {
        auto       scene = engine::Scene{};
        const auto ent   = scene.createEntity("BuiltInActor");

        ARU_EXPECT(scene.has<engine::TransformComponent>(ent));
        ARU_EXPECT(scene.get<engine::NameComponent>(ent) != nullptr);
        ARU_EXPECT_EQ(scene.get<engine::NameComponent>(ent)->name, std::string{"BuiltInActor"});

        auto* mesh = scene.emplace<engine::MeshRendererComponent>(ent, engine::MeshRendererComponent{
            .mesh_kind = engine::PrimitiveMeshKind::Sphere,
            .visible   = true
        });
        ARU_EXPECT(mesh != nullptr);
        ARU_EXPECT(scene.has<engine::MeshRendererComponent>(ent));
        ARU_EXPECT(scene.meshRenderers().has(ent));
        ARU_EXPECT_EQ(scene.get<engine::MeshRendererComponent>(ent)->mesh_kind, engine::PrimitiveMeshKind::Sphere);
        ARU_EXPECT_EQ(scene.customPoolCount(), static_cast<size_t>(0u));

        ARU_EXPECT(scene.remove<engine::MeshRendererComponent>(ent));
        ARU_EXPECT(!scene.meshRenderers().has(ent));
        ARU_EXPECT_EQ(scene.customPoolCount(), static_cast<size_t>(0u));
    }

    // 4. Multi-component forEach (mutable & const) and count.
    {
        auto       scene = engine::Scene{};
        const auto e1    = scene.createEntity("E1"); // Transform + Velocity + Health
        const auto e2    = scene.createEntity("E2"); // Transform + Velocity + Health
        const auto e3    = scene.createEntity("E3"); // Transform + Velocity
        const auto e4    = scene.createEntity("E4"); // Transform + Health
        const auto e5    = scene.createEntity("E5"); // Transform only

        scene.transforms().get(e1)->position = {1.0f, 0.0f, 0.0f};
        scene.transforms().get(e2)->position = {2.0f, 0.0f, 0.0f};
        scene.transforms().get(e3)->position = {3.0f, 0.0f, 0.0f};
        scene.transforms().get(e4)->position = {4.0f, 0.0f, 0.0f};
        scene.transforms().get(e5)->position = {5.0f, 0.0f, 0.0f};

        ARU_EXPECT(scene.emplace<TestVelocity>(e1, 10.0f, 0.0f) != nullptr);
        ARU_EXPECT(scene.emplace<TestVelocity>(e2, 20.0f, 0.0f) != nullptr);
        ARU_EXPECT(scene.emplace<TestVelocity>(e3, 30.0f, 0.0f) != nullptr);

        ARU_EXPECT(scene.emplace<TestHealth>(e1, TestHealth{.hp = 10, .max_hp = 100}) != nullptr);
        ARU_EXPECT(scene.emplace<TestHealth>(e2, TestHealth{.hp = 20, .max_hp = 100}) != nullptr);
        ARU_EXPECT(scene.emplace<TestHealth>(e4, TestHealth{.hp = 40, .max_hp = 100}) != nullptr);

        const auto pools_before = scene.customPoolCount();
        ARU_EXPECT_EQ((scene.count<engine::TransformComponent, TestVelocity>()), static_cast<size_t>(3u));
        ARU_EXPECT_EQ((scene.count<engine::TransformComponent, TestVelocity, TestHealth>()), static_cast<size_t>(2u));
        ARU_EXPECT_EQ((scene.count<TestHealth, TestUnregisteredTag>()), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(scene.customPoolCount(), pools_before);

        auto mutated_count = uint32_t{0u};
        scene.forEach<engine::TransformComponent, TestVelocity>([&mutated_count](engine::EntityId, engine::TransformComponent& tr, TestVelocity& vel) {
            tr.position.x += vel.vx;
            ++mutated_count;
        });
        ARU_EXPECT_EQ(mutated_count, uint32_t{3u});
        ARU_EXPECT(approxEq(scene.transforms().get(e1)->position.x, 11.0f));
        ARU_EXPECT(approxEq(scene.transforms().get(e2)->position.x, 22.0f));
        ARU_EXPECT(approxEq(scene.transforms().get(e3)->position.x, 33.0f));
        ARU_EXPECT(approxEq(scene.transforms().get(e4)->position.x, 4.0f));
        ARU_EXPECT(approxEq(scene.transforms().get(e5)->position.x, 5.0f));

        const auto& const_scene = scene;
        auto        hp_sum      = int32_t{0};
        auto        const_hits  = uint32_t{0u};
        const_scene.forEach<engine::TransformComponent, TestVelocity, TestHealth>([&](engine::EntityId, const engine::TransformComponent&, const TestVelocity&, const TestHealth& h) {
            hp_sum += h.hp;
            ++const_hits;
        });
        ARU_EXPECT_EQ(const_hits, uint32_t{2u});
        ARU_EXPECT_EQ(hp_sum, int32_t{30});

        // Querying an unregistered component type executes 0 times and allocates no pool.
        auto unreg_hits = uint32_t{0u};
        scene.forEach<TestHealth, TestUnregisteredTag>([&unreg_hits](engine::EntityId, TestHealth&, TestUnregisteredTag&) {
            ++unreg_hits;
        });
        ARU_EXPECT_EQ(unreg_hits, uint32_t{0u});
        ARU_EXPECT_EQ(scene.customPoolCount(), pools_before);
    }
}

ARU_TEST("engine.Collision 2D/3D bounds, raycast, overlaps, and ARUCSN round-trip") {
    // 1. ColliderShape round-trip & isCollider2D.
    for (auto raw = uint32_t{0u}; raw <= 3u; ++raw) {
        const auto shape      = static_cast<engine::ColliderShape>(raw);
        const auto shape_name = engine::colliderShapeName(shape);
        auto       parsed     = engine::ColliderShape::Aabb3D;
        ARU_EXPECT(engine::tryParseColliderShape(shape_name, parsed));
        ARU_EXPECT_EQ(parsed, shape);
        const auto expect_2d = (shape == engine::ColliderShape::Aabb2D || shape == engine::ColliderShape::Circle2D);
        ARU_EXPECT_EQ(engine::isCollider2D(shape), expect_2d);
    }
    auto bad_shape = engine::ColliderShape::Sphere3D;
    ARU_EXPECT(!engine::tryParseColliderShape("Capsule9D", bad_shape));

    // 2. Layer/mask compatibility (symmetric).
    const auto col_a = engine::ColliderComponent{.layer_mask = 1u, .collide_mask = 2u};
    const auto col_b = engine::ColliderComponent{.layer_mask = 2u, .collide_mask = 1u};
    const auto col_c = engine::ColliderComponent{.layer_mask = 2u, .collide_mask = 4u};
    ARU_EXPECT(engine::colliderLayersCompatible(col_a, col_b));
    ARU_EXPECT(!engine::colliderLayersCompatible(col_a, col_c));

    // 3. computeWorldBounds with parent -> child transform hierarchy (translation, rotation, non-uniform scale).
    {
        auto       scene  = engine::Scene{};
        const auto parent = scene.createEntity("Parent");
        const auto child  = scene.createEntity("Child");
        ARU_EXPECT(scene.setParent(child, parent));

        constexpr auto half_pi = 1.5707963f;
        scene.transforms().get(parent)->position       = {10.0f, 0.0f, 0.0f};
        scene.transforms().get(parent)->rotation_euler = {0.0f, half_pi, 0.0f};
        scene.transforms().get(child)->position        = {0.0f, 0.0f, 2.0f};
        scene.transforms().get(child)->scale           = {1.0f, 2.0f, 3.0f};

        const auto box_col = engine::ColliderComponent{
            .shape        = engine::ColliderShape::Aabb3D,
            .offset       = {0.0f, 1.0f, 0.0f},
            .half_extents = {1.0f, 0.5f, 0.5f}
        };
        const auto box_b = engine::computeWorldBounds(scene, child, box_col);
        // Rotated +90 deg around Y: local +Z maps to +X, X/Z half extents swap.
        ARU_EXPECT(vec3ApproxEq(box_b.center, {12.0f, 2.0f, 0.0f}, 0.01f));
        ARU_EXPECT(vec3ApproxEq(box_b.half_extents, {1.5f, 1.0f, 1.0f}, 0.01f));

        const auto sph_col = engine::ColliderComponent{
            .shape  = engine::ColliderShape::Sphere3D,
            .radius = 2.0f
        };
        const auto sph_b = engine::computeWorldBounds(scene, child, sph_col);
        ARU_EXPECT(approxEq(sph_b.radius, 6.0f, 0.01f));

        // 2D circle ignores Z scale.
        scene.transforms().get(child)->scale = {2.0f, 3.0f, 10.0f};
        const auto cir_col = engine::ColliderComponent{
            .shape  = engine::ColliderShape::Circle2D,
            .radius = 1.5f
        };
        const auto cir_b = engine::computeWorldBounds(scene, child, cir_col);
        ARU_EXPECT(approxEq(cir_b.radius, 4.5f, 0.01f));
        ARU_EXPECT(approxEq(cir_b.center.z, 0.0f));
    }

    // 4. testBoundsOverlap across all 3D pairs, all 2D pairs, and 2D<->3D rejection.
    {
        auto n   = math::Vec3{};
        auto pen = 0.0f;

        const auto box3_a = engine::WorldBounds{.shape = engine::ColliderShape::Aabb3D, .center = {0.0f, 0.0f, 0.0f}, .half_extents = {1.0f, 1.0f, 1.0f}};
        const auto box3_b = engine::WorldBounds{.shape = engine::ColliderShape::Aabb3D, .center = {1.5f, 0.0f, 0.0f}, .half_extents = {1.0f, 1.0f, 1.0f}};
        ARU_EXPECT(engine::testBoundsOverlap(box3_a, box3_b, &n, &pen));
        ARU_EXPECT(vec3ApproxEq(n, {1.0f, 0.0f, 0.0f}));
        ARU_EXPECT(approxEq(pen, 0.5f));

        const auto sph3_a = engine::WorldBounds{.shape = engine::ColliderShape::Sphere3D, .center = {0.0f, 0.0f, 0.0f}, .radius = 1.0f};
        const auto sph3_b = engine::WorldBounds{.shape = engine::ColliderShape::Sphere3D, .center = {0.0f, 1.5f, 0.0f}, .radius = 1.0f};
        ARU_EXPECT(engine::testBoundsOverlap(sph3_a, sph3_b, &n, &pen));
        ARU_EXPECT(vec3ApproxEq(n, {0.0f, 1.0f, 0.0f}));
        ARU_EXPECT(approxEq(pen, 0.5f));

        const auto sph3_c = engine::WorldBounds{.shape = engine::ColliderShape::Sphere3D, .center = {1.2f, 0.0f, 0.0f}, .radius = 0.5f};
        ARU_EXPECT(engine::testBoundsOverlap(box3_a, sph3_c, &n, &pen));
        ARU_EXPECT(vec3ApproxEq(n, {1.0f, 0.0f, 0.0f}));
        ARU_EXPECT(approxEq(pen, 0.3f));

        // Flipped order reverses normal so it still points from a -> b.
        ARU_EXPECT(engine::testBoundsOverlap(sph3_c, box3_a, &n, &pen));
        ARU_EXPECT(vec3ApproxEq(n, {-1.0f, 0.0f, 0.0f}));
        ARU_EXPECT(approxEq(pen, 0.3f));

        const auto box2_a = engine::WorldBounds{.shape = engine::ColliderShape::Aabb2D, .center = {0.0f, 0.0f, 0.0f}, .half_extents = {2.0f, 2.0f, 0.0f}};
        const auto box2_b = engine::WorldBounds{.shape = engine::ColliderShape::Aabb2D, .center = {0.0f, 3.0f, 0.0f}, .half_extents = {2.0f, 2.0f, 0.0f}};
        ARU_EXPECT(engine::testBoundsOverlap(box2_a, box2_b, &n, &pen));
        ARU_EXPECT(vec3ApproxEq(n, {0.0f, 1.0f, 0.0f}));
        ARU_EXPECT(approxEq(pen, 1.0f));

        const auto cir2_a = engine::WorldBounds{.shape = engine::ColliderShape::Circle2D, .center = {0.0f, 0.0f, 0.0f}, .radius = 1.0f};
        const auto cir2_b = engine::WorldBounds{.shape = engine::ColliderShape::Circle2D, .center = {1.0f, 0.0f, 0.0f}, .radius = 0.5f};
        ARU_EXPECT(engine::testBoundsOverlap(cir2_a, cir2_b, &n, &pen));
        ARU_EXPECT(vec3ApproxEq(n, {1.0f, 0.0f, 0.0f}));
        ARU_EXPECT(approxEq(pen, 0.5f));

        const auto cir2_c = engine::WorldBounds{.shape = engine::ColliderShape::Circle2D, .center = {2.5f, 0.0f, 0.0f}, .radius = 1.0f};
        ARU_EXPECT(engine::testBoundsOverlap(box2_a, cir2_c, &n, &pen));
        ARU_EXPECT(vec3ApproxEq(n, {1.0f, 0.0f, 0.0f}));
        ARU_EXPECT(approxEq(pen, 0.5f));
        ARU_EXPECT(engine::testBoundsOverlap(cir2_c, box2_a, &n, &pen));
        ARU_EXPECT(vec3ApproxEq(n, {-1.0f, 0.0f, 0.0f}));
        ARU_EXPECT(approxEq(pen, 0.5f));

        // 2D vs 3D always false.
        ARU_EXPECT(!engine::testBoundsOverlap(box2_a, box3_a));
        ARU_EXPECT(!engine::testBoundsOverlap(cir2_a, sph3_a));
    }

    // 5. raycast3D, overlapPoint2D, overlapSphere3D, overlapBox3D, collectOverlaps.
    {
        auto       scene    = engine::Scene{};
        const auto near_box = scene.createEntity("NearBox");
        const auto far_sph  = scene.createEntity("FarSphere");
        const auto trig_sph = scene.createEntity("TriggerSphere");
        const auto dis_box  = scene.createEntity("DisabledBox");
        const auto ui_rect  = scene.createEntity("UiRect");
        const auto ui_cir   = scene.createEntity("UiCircle");

        scene.transforms().get(near_box)->position = {0.0f, 0.0f, -5.0f};
        scene.transforms().get(far_sph)->position  = {0.0f, 0.0f, -10.0f};
        scene.transforms().get(trig_sph)->position = {0.0f, 0.0f, -2.5f};
        scene.transforms().get(dis_box)->position  = {0.0f, 0.0f, -1.0f};
        scene.transforms().get(ui_rect)->position  = {10.0f, 20.0f, 0.0f};
        scene.transforms().get(ui_cir)->position   = {12.0f, 20.0f, 0.0f};

        ARU_EXPECT(scene.emplace<engine::ColliderComponent>(near_box, engine::ColliderComponent{.shape = engine::ColliderShape::Aabb3D, .half_extents = {1.0f, 1.0f, 1.0f}, .layer_mask = 1u}) != nullptr);
        ARU_EXPECT(scene.emplace<engine::ColliderComponent>(far_sph, engine::ColliderComponent{.shape = engine::ColliderShape::Sphere3D, .radius = 1.5f, .layer_mask = 2u}) != nullptr);
        ARU_EXPECT(scene.emplace<engine::ColliderComponent>(trig_sph, engine::ColliderComponent{.shape = engine::ColliderShape::Sphere3D, .radius = 0.8f, .layer_mask = 1u, .is_trigger = true}) != nullptr);
        ARU_EXPECT(scene.emplace<engine::ColliderComponent>(dis_box, engine::ColliderComponent{.shape = engine::ColliderShape::Aabb3D, .half_extents = {1.0f, 1.0f, 1.0f}, .layer_mask = 1u, .enabled = false}) != nullptr);
        ARU_EXPECT(scene.emplace<engine::ColliderComponent>(ui_rect, engine::ColliderComponent{.shape = engine::ColliderShape::Aabb2D, .half_extents = {4.0f, 4.0f, 0.0f}, .layer_mask = 8u}) != nullptr);
        ARU_EXPECT(scene.emplace<engine::ColliderComponent>(ui_cir, engine::ColliderComponent{.shape = engine::ColliderShape::Circle2D, .radius = 3.0f, .layer_mask = 8u, .is_trigger = true}) != nullptr);

        // With triggers included -> hits trig_sph at z = -1.7 (distance 1.7).
        const auto hit_trig = engine::raycast3D(scene, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, -1.0f}, 100.0f, 0xFFFFFFFFu, true);
        ARU_EXPECT(hit_trig.has_value());
        if (hit_trig.has_value()) {
            ARU_EXPECT_EQ(hit_trig->entity, trig_sph);
            ARU_EXPECT(hit_trig->is_trigger);
            ARU_EXPECT(approxEq(hit_trig->distance, 1.7f, 0.01f));
        }

        // Excluding triggers -> hits near_box at z = -4.0 (distance 4.0).
        const auto hit_solid = engine::raycast3D(scene, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, -1.0f}, 100.0f, 0xFFFFFFFFu, false);
        ARU_EXPECT(hit_solid.has_value());
        if (hit_solid.has_value()) {
            ARU_EXPECT_EQ(hit_solid->entity, near_box);
            ARU_EXPECT(approxEq(hit_solid->distance, 4.0f, 0.01f));
            ARU_EXPECT(vec3ApproxEq(hit_solid->normal, {0.0f, 0.0f, 1.0f}));
        }

        // Layer mask 2u only -> hits far_sph.
        const auto hit_mask = engine::raycast3D(scene, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, -1.0f}, 100.0f, 2u, true);
        ARU_EXPECT(hit_mask.has_value() && hit_mask->entity == far_sph);

        // Origin inside sphere -> distance == 0.
        const auto hit_inside = engine::raycast3D(scene, {0.0f, 0.0f, -10.0f}, {0.0f, 0.0f, -1.0f}, 100.0f, 2u, true);
        ARU_EXPECT(hit_inside.has_value() && hit_inside->entity == far_sph && approxEq(hit_inside->distance, 0.0f));

        // Guards: zero direction / non-finite / negative max distance.
        ARU_EXPECT(!engine::raycast3D(scene, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}).has_value());
        ARU_EXPECT(!engine::raycast3D(scene, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, -1.0f}, -5.0f).has_value());
        ARU_EXPECT(!engine::raycast3D(scene, {std::numeric_limits<float>::quiet_NaN(), 0.0f, 0.0f}, {0.0f, 0.0f, -1.0f}).has_value());

        auto entities = std::vector<engine::EntityId>{};
        ARU_EXPECT_EQ(engine::overlapPoint2D(scene, {11.0f, 20.0f}, entities), static_cast<size_t>(2u));
        ARU_EXPECT_EQ(engine::overlapPoint2D(scene, {11.0f, 20.0f}, entities, 0xFFFFFFFFu, false), static_cast<size_t>(1u));
        ARU_EXPECT_EQ(engine::overlapSphere3D(scene, {0.0f, 0.0f, -4.0f}, 2.0f, entities), static_cast<size_t>(2u));
        ARU_EXPECT_EQ(engine::overlapBox3D(scene, {0.0f, 0.0f, -5.0f}, {1.5f, 1.5f, 1.5f}, entities, 0xFFFFFFFFu, false), static_cast<size_t>(1u));

        // collectOverlaps: ui_rect <-> ui_cir overlaps (trigger=true), 3D entities are separated.
        auto pairs = std::vector<engine::CollisionPair>{};
        ARU_EXPECT_EQ(engine::collectOverlaps(scene, pairs), static_cast<size_t>(1u));
        if (!pairs.empty()) {
            ARU_EXPECT(pairs[0].is_trigger);
            const auto matches_ui = (pairs[0].entity_a == ui_rect && pairs[0].entity_b == ui_cir) ||
                                    (pairs[0].entity_a == ui_cir && pairs[0].entity_b == ui_rect);
            ARU_EXPECT(matches_ui);
        }
    }

    // 6. ARUCSN round-trip for all 4 ColliderShape variants + malformed rejection.
    {
        auto       src = engine::Scene{};
        const auto e0  = src.createEntityWithUid(1u, "Box3");
        const auto e1  = src.createEntityWithUid(2u, "Sph3");
        const auto e2  = src.createEntityWithUid(3u, "Box2");
        const auto e3  = src.createEntityWithUid(4u, "Cir2");

        ARU_EXPECT(src.emplace<engine::ColliderComponent>(e0, engine::ColliderComponent{.shape = engine::ColliderShape::Aabb3D, .offset = {0.1f, 0.2f, 0.3f}, .half_extents = {1.5f, 2.0f, 0.5f}, .layer_mask = 1u, .collide_mask = 7u, .is_trigger = false, .enabled = true}) != nullptr);
        ARU_EXPECT(src.emplace<engine::ColliderComponent>(e1, engine::ColliderComponent{.shape = engine::ColliderShape::Sphere3D, .radius = 2.25f, .layer_mask = 4u, .collide_mask = 1u, .is_trigger = true, .enabled = true}) != nullptr);
        ARU_EXPECT(src.emplace<engine::ColliderComponent>(e2, engine::ColliderComponent{.shape = engine::ColliderShape::Aabb2D, .half_extents = {32.0f, 16.0f, 0.0f}, .layer_mask = 8u, .collide_mask = 8u, .is_trigger = false, .enabled = false}) != nullptr);
        ARU_EXPECT(src.emplace<engine::ColliderComponent>(e3, engine::ColliderComponent{.shape = engine::ColliderShape::Circle2D, .radius = 12.5f, .layer_mask = 16u, .collide_mask = 0xFFFFFFFFu, .is_trigger = true, .enabled = true}) != nullptr);

        const auto text = engine::serializeSceneToArucsn(src, "CollisionRT");
        ARU_EXPECT(text.find("collider.shape = Sphere3D") != std::string::npos);

        auto       dst = engine::Scene{};
        const auto res = engine::deserializeSceneFromArucsn(text, dst, nullptr);
        ARU_EXPECT(res.has_value());
        if (res.has_value()) {
            const auto* c0 = dst.get<engine::ColliderComponent>(dst.findEntityByUid(1u));
            const auto* c1 = dst.get<engine::ColliderComponent>(dst.findEntityByUid(2u));
            const auto* c2 = dst.get<engine::ColliderComponent>(dst.findEntityByUid(3u));
            const auto* c3 = dst.get<engine::ColliderComponent>(dst.findEntityByUid(4u));
            ARU_EXPECT(c0 != nullptr && c1 != nullptr && c2 != nullptr && c3 != nullptr);
            if (c0 != nullptr) {
                ARU_EXPECT_EQ(c0->shape, engine::ColliderShape::Aabb3D);
                ARU_EXPECT(vec3ApproxEq(c0->offset, {0.1f, 0.2f, 0.3f}));
                ARU_EXPECT(vec3ApproxEq(c0->half_extents, {1.5f, 2.0f, 0.5f}));
                ARU_EXPECT_EQ(c0->layer_mask, uint32_t{1u});
                ARU_EXPECT_EQ(c0->collide_mask, uint32_t{7u});
            }
            if (c1 != nullptr) {
                ARU_EXPECT_EQ(c1->shape, engine::ColliderShape::Sphere3D);
                ARU_EXPECT(approxEq(c1->radius, 2.25f));
                ARU_EXPECT(c1->is_trigger);
            }
            if (c2 != nullptr) {
                ARU_EXPECT_EQ(c2->shape, engine::ColliderShape::Aabb2D);
                ARU_EXPECT(!c2->enabled);
            }
            if (c3 != nullptr) {
                ARU_EXPECT_EQ(c3->shape, engine::ColliderShape::Circle2D);
                ARU_EXPECT(approxEq(c3->radius, 12.5f));
            }
        }

        // Malformed collider key rejected without mutating destination Scene.
        auto       guarded = engine::Scene{};
        static_cast<void>(guarded.createEntityWithUid(99u, "Keep"));
        const auto bad_shape_res = engine::deserializeSceneFromArucsn(
            "ARUCSN 1\n[entity 1]\nname = BadCol\ncollider.shape = TriangleMesh\n",
            guarded,
            nullptr
        );
        ARU_EXPECT(!bad_shape_res.has_value());
        ARU_EXPECT_EQ(guarded.entityCount(), static_cast<size_t>(1u));
        ARU_EXPECT(guarded.findEntityByUid(99u).isValid());
    }
}

ARU_TEST("engine.Collision shapeCast 3D and 2D") {
    auto scene = engine::Scene{};

    // 3D targets: wall AABB, sphere, trigger box.
    const auto wall = scene.createEntity("Wall3D");
    scene.transforms().get(wall)->position = {0.0f, 0.0f, -5.0f};
    ARU_EXPECT(scene.emplace<engine::ColliderComponent>(wall, engine::ColliderComponent{
        .shape = engine::ColliderShape::Aabb3D, .half_extents = {2.0f, 2.0f, 0.5f}, .layer_mask = 1u, .collide_mask = 1u
    }) != nullptr);

    const auto sph = scene.createEntity("Sphere3D");
    scene.transforms().get(sph)->position = {5.0f, 0.0f, 0.0f};
    ARU_EXPECT(scene.emplace<engine::ColliderComponent>(sph, engine::ColliderComponent{
        .shape = engine::ColliderShape::Sphere3D, .radius = 1.0f, .layer_mask = 2u, .collide_mask = 1u
    }) != nullptr);

    const auto trig = scene.createEntity("Trigger3D");
    scene.transforms().get(trig)->position = {0.0f, 0.0f, -2.5f};
    ARU_EXPECT(scene.emplace<engine::ColliderComponent>(trig, engine::ColliderComponent{
        .shape = engine::ColliderShape::Aabb3D, .half_extents = {0.5f, 0.5f, 0.5f}, .layer_mask = 1u, .collide_mask = 1u, .is_trigger = true
    }) != nullptr);

    // Box3D vs Aabb3D (ignoring trigger).
    const auto box_hit = engine::shapeCastBox3D(scene, {0.0f, 0.0f, 0.0f}, {0.5f, 0.5f, 0.5f}, {0.0f, 0.0f, -1.0f}, 20.0f, 0xFFFFFFFFu, false);
    ARU_EXPECT(box_hit.has_value() && box_hit->entity == wall);
    if (box_hit.has_value()) {
        ARU_EXPECT(approxEq(box_hit->distance, 4.0f, 1e-2f));
        ARU_EXPECT(approxEq(box_hit->fraction, 0.2f, 1e-2f));
        ARU_EXPECT(vec3ApproxEq(box_hit->normal, {0.0f, 0.0f, 1.0f}, 1e-2f));
        ARU_EXPECT(!box_hit->started_penetrating);
    }

    // Trigger is hit when include_triggers = true.
    const auto trig_hit = engine::shapeCastBox3D(scene, {0.0f, 0.0f, 0.0f}, {0.5f, 0.5f, 0.5f}, {0.0f, 0.0f, -1.0f}, 20.0f, 0xFFFFFFFFu, true);
    ARU_EXPECT(trig_hit.has_value() && trig_hit->entity == trig && trig_hit->is_trigger);

    // ignore_entity skips trigger.
    const auto skip_hit = engine::shapeCastBox3D(scene, {0.0f, 0.0f, 0.0f}, {0.5f, 0.5f, 0.5f}, {0.0f, 0.0f, -1.0f}, 20.0f, 0xFFFFFFFFu, true, trig);
    ARU_EXPECT(skip_hit.has_value() && skip_hit->entity == wall);

    // Sphere3D vs Aabb3D face hit & corner hit.
    const auto sph_face = engine::shapeCastSphere3D(scene, {0.0f, 0.0f, 0.0f}, 0.5f, {0.0f, 0.0f, -1.0f}, 20.0f, 0xFFFFFFFFu, false);
    ARU_EXPECT(sph_face.has_value() && sph_face->entity == wall && approxEq(sph_face->distance, 4.0f, 1e-2f));

    const auto sph_corner = engine::shapeCastSphere3D(scene, {3.0f, 0.0f, -3.5f}, 0.5f, {-1.0f, 0.0f, -1.0f}, 10.0f, 0xFFFFFFFFu, false);
    ARU_EXPECT(sph_corner.has_value() && sph_corner->entity == wall && !sph_corner->started_penetrating);

    // Sphere3D vs Sphere3D with query_mask filtering.
    const auto sph_vs_sph = engine::shapeCastSphere3D(scene, {0.0f, 0.0f, 0.0f}, 0.5f, {1.0f, 0.0f, 0.0f}, 20.0f, 2u, false);
    ARU_EXPECT(sph_vs_sph.has_value() && sph_vs_sph->entity == sph && approxEq(sph_vs_sph->distance, 3.5f, 1e-2f));
    ARU_EXPECT(!engine::shapeCastSphere3D(scene, {0.0f, 0.0f, 0.0f}, 0.5f, {1.0f, 0.0f, 0.0f}, 20.0f, 1u, false).has_value());

    // Box3D vs Sphere3D (symmetric sweep).
    const auto box_vs_sph = engine::shapeCastBox3D(scene, {0.0f, 0.0f, 0.0f}, {0.5f, 0.5f, 0.5f}, {1.0f, 0.0f, 0.0f}, 20.0f, 2u, false);
    ARU_EXPECT(box_vs_sph.has_value() && box_vs_sph->entity == sph && approxEq(box_vs_sph->distance, 3.5f, 1e-2f));

    // Started penetrating check.
    const auto pen_hit = engine::shapeCastSphere3D(scene, {0.0f, 0.0f, -5.0f}, 0.5f, {0.0f, 0.0f, -1.0f}, 10.0f, 0xFFFFFFFFu, false);
    ARU_EXPECT(pen_hit.has_value() && pen_hit->started_penetrating && approxEq(pen_hit->distance, 0.0f));

    // Guards against NaN / zero direction / negative distance.
    ARU_EXPECT(!engine::shapeCastSphere3D(scene, {0.0f, 0.0f, 0.0f}, 0.5f, {0.0f, 0.0f, 0.0f}, 10.0f).has_value());
    ARU_EXPECT(!engine::shapeCastBox3D(scene, {0.0f, 0.0f, 0.0f}, {0.5f, 0.5f, 0.5f}, {1.0f, 0.0f, 0.0f}, -1.0f).has_value());
    ARU_EXPECT(!engine::shapeCastSphere3D(scene, {std::numeric_limits<float>::quiet_NaN(), 0.0f, 0.0f}, 0.5f, {1.0f, 0.0f, 0.0f}, 10.0f).has_value());

    // 2D targets: Box2D & Circle2D.
    const auto wall2 = scene.createEntity("Wall2D");
    scene.transforms().get(wall2)->position = {6.0f, 0.0f, 0.0f};
    ARU_EXPECT(scene.emplace<engine::ColliderComponent>(wall2, engine::ColliderComponent{
        .shape = engine::ColliderShape::Aabb2D, .half_extents = {1.0f, 3.0f, 0.0f}
    }) != nullptr);
    const auto cir2 = scene.createEntity("Circle2D");
    scene.transforms().get(cir2)->position = {0.0f, 5.0f, 0.0f};
    ARU_EXPECT(scene.emplace<engine::ColliderComponent>(cir2, engine::ColliderComponent{
        .shape = engine::ColliderShape::Circle2D, .radius = 1.0f
    }) != nullptr);

    const auto c2_vs_box = engine::shapeCastCircle2D(scene, {0.0f, 0.0f}, 0.5f, {1.0f, 0.0f}, 20.0f);
    ARU_EXPECT(c2_vs_box.has_value() && c2_vs_box->entity == wall2 && approxEq(c2_vs_box->distance, 4.5f, 1e-2f));
    const auto b2_vs_box = engine::shapeCastBox2D(scene, {0.0f, 0.0f}, {0.5f, 0.5f}, {1.0f, 0.0f}, 20.0f);
    ARU_EXPECT(b2_vs_box.has_value() && b2_vs_box->entity == wall2 && approxEq(b2_vs_box->distance, 4.5f, 1e-2f));
    const auto c2_vs_c2 = engine::shapeCastCircle2D(scene, {0.0f, 0.0f}, 0.5f, {0.0f, 1.0f}, 20.0f);
    ARU_EXPECT(c2_vs_c2.has_value() && c2_vs_c2->entity == cir2 && approxEq(c2_vs_c2->distance, 3.5f, 1e-2f));
    const auto b2_vs_c2 = engine::shapeCastBox2D(scene, {0.0f, 0.0f}, {0.5f, 0.5f}, {0.0f, 1.0f}, 20.0f);
    ARU_EXPECT(b2_vs_c2.has_value() && b2_vs_c2->entity == cir2 && approxEq(b2_vs_c2->distance, 3.5f, 1e-2f));
}

ARU_TEST("engine.Collision moveAndSlide 3D and 2D") {
    // 3D wall slide + corner wedge + trigger passthrough.
    {
        auto scene = engine::Scene{};
        const auto player = scene.createEntity("Player3D");
        scene.transforms().get(player)->position = {0.0f, 0.5f, 0.0f};
        ARU_EXPECT(scene.emplace<engine::ColliderComponent>(player, engine::ColliderComponent{
            .shape = engine::ColliderShape::Sphere3D, .radius = 0.5f
        }) != nullptr);

        const auto wall_x = scene.createEntity("WallX");
        scene.transforms().get(wall_x)->position = {2.0f, 0.5f, 0.0f};
        ARU_EXPECT(scene.emplace<engine::ColliderComponent>(wall_x, engine::ColliderComponent{
            .shape = engine::ColliderShape::Aabb3D, .half_extents = {0.5f, 1.0f, 5.0f}
        }) != nullptr);

        const auto wall_z = scene.createEntity("WallZ");
        scene.transforms().get(wall_z)->position = {0.0f, 0.5f, 2.0f};
        ARU_EXPECT(scene.emplace<engine::ColliderComponent>(wall_z, engine::ColliderComponent{
            .shape = engine::ColliderShape::Aabb3D, .half_extents = {5.0f, 1.0f, 0.5f}
        }) != nullptr);

        // Trigger right in front must NOT block moveAndSlide.
        const auto trig = scene.createEntity("CoinTrigger");
        scene.transforms().get(trig)->position = {0.6f, 0.5f, 0.0f};
        ARU_EXPECT(scene.emplace<engine::ColliderComponent>(trig, engine::ColliderComponent{
            .shape = engine::ColliderShape::Sphere3D, .radius = 0.4f, .is_trigger = true
        }) != nullptr);

        // Slide diagonally into WallX -> X stops near 1.0, Z moves freely.
        const auto res1 = engine::moveAndSlide3D(scene, player, {2.0f, 0.0f, 0.5f}, 4u, 0.005f);
        ARU_EXPECT(res1.hit_wall && res1.slide_iterations >= 1u);
        const auto p1 = scene.transforms().get(player)->position;
        ARU_EXPECT(p1.x <= 1.01f && p1.z > 0.40f);

        // Drive diagonally into 90-degree corner (WallX & WallZ) -> stopped safely inside arena.
        const auto res2 = engine::moveAndSlide3D(scene, player, {2.0f, 0.0f, 3.0f}, 4u, 0.005f);
        ARU_EXPECT(res2.hit_wall);
        const auto p2 = scene.transforms().get(player)->position;
        ARU_EXPECT(p2.x <= 1.01f && p2.z <= 1.01f);
    }

    // 2D circle slide & corner stop.
    {
        auto scene = engine::Scene{};
        const auto actor = scene.createEntity("Actor2D");
        scene.transforms().get(actor)->position = {0.0f, 0.0f, 0.0f};
        ARU_EXPECT(scene.emplace<engine::ColliderComponent>(actor, engine::ColliderComponent{
            .shape = engine::ColliderShape::Circle2D, .radius = 0.5f
        }) != nullptr);

        const auto w_right = scene.createEntity("WallRight");
        scene.transforms().get(w_right)->position = {2.0f, 0.0f, 0.0f};
        ARU_EXPECT(scene.emplace<engine::ColliderComponent>(w_right, engine::ColliderComponent{
            .shape = engine::ColliderShape::Aabb2D, .half_extents = {0.5f, 5.0f, 0.0f}
        }) != nullptr);

        const auto w_top = scene.createEntity("WallTop");
        scene.transforms().get(w_top)->position = {0.0f, 2.0f, 0.0f};
        ARU_EXPECT(scene.emplace<engine::ColliderComponent>(w_top, engine::ColliderComponent{
            .shape = engine::ColliderShape::Aabb2D, .half_extents = {5.0f, 0.5f, 0.0f}
        }) != nullptr);

        const auto res = engine::moveAndSlide2D(scene, actor, {2.0f, 0.5f}, 4u, 0.005f);
        ARU_EXPECT(res.hit_wall);
        const auto p1 = scene.transforms().get(actor)->position;
        ARU_EXPECT(p1.x <= 1.01f && p1.y > 0.40f);

        static_cast<void>(engine::moveAndSlide2D(scene, actor, {2.0f, 3.0f}, 4u, 0.005f));
        const auto p2 = scene.transforms().get(actor)->position;
        ARU_EXPECT(p2.x <= 1.01f && p2.y <= 1.01f);
    }
}

ARU_TEST("engine.Collision SpatialGrid Broadphase and ContactTracker") {
    auto scene = engine::Scene{};
    constexpr auto count = uint32_t{150u};
    for (auto i = uint32_t{0u}; i < count; ++i) {
        const auto gx  = static_cast<float>(i % 15u) * 5.0f - 35.0f;
        const auto gz  = static_cast<float>(i / 15u) * 5.0f - 25.0f;
        const auto ent = scene.createEntity("GridItem");
        scene.transforms().get(ent)->position = {gx, 0.0f, gz};
        ARU_EXPECT(scene.emplace<engine::ColliderComponent>(ent, engine::ColliderComponent{
            .shape = engine::ColliderShape::Sphere3D, .radius = 0.6f
        }) != nullptr);
    }

    // Add 3 controlled overlapping pairs (including negative coordinates).
    const auto ov_a = scene.createEntity("OvA");
    scene.transforms().get(ov_a)->position = {-35.0f, 0.0f, -25.0f};
    ARU_EXPECT(scene.emplace<engine::ColliderComponent>(ov_a, engine::ColliderComponent{.shape = engine::ColliderShape::Sphere3D, .radius = 0.6f}) != nullptr);

    const auto ov_b = scene.createEntity("OvB");
    scene.transforms().get(ov_b)->position = {10.0f, 0.0f, 0.0f};
    ARU_EXPECT(scene.emplace<engine::ColliderComponent>(ov_b, engine::ColliderComponent{.shape = engine::ColliderShape::Sphere3D, .radius = 0.6f}) != nullptr);

    // Giant collider exercising large_entries path (> 64 cells).
    const auto giant = scene.createEntity("Giant");
    scene.transforms().get(giant)->position = {20.0f, 0.0f, 20.0f};
    ARU_EXPECT(scene.emplace<engine::ColliderComponent>(giant, engine::ColliderComponent{
        .shape = engine::ColliderShape::Aabb3D, .half_extents = {14.0f, 14.0f, 14.0f}
    }) != nullptr);

    auto bf_pairs = std::vector<engine::CollisionPair>{};
    auto bp_pairs = std::vector<engine::CollisionPair>{};
    auto grid     = engine::SpatialGrid{4.0f, 1024u};
    grid.rebuild(scene);
    const auto bf_count = engine::collectOverlaps(scene, bf_pairs);
    const auto bp_count = grid.collectOverlaps(bp_pairs);
    ARU_EXPECT_EQ(bp_count, bf_count);

    const auto total_entries = grid.entryCount();
    const auto bf_candidates = (total_entries * (total_entries - 1u)) / 2u;
    ARU_EXPECT(grid.lastCandidatePairCount() < (bf_candidates / 4u));

    // shapeCast with broadphase matches brute-force.
    const auto sc_bf = engine::shapeCastSphere3D(scene, {-35.0f, 0.0f, -30.0f}, 0.5f, {0.0f, 0.0f, 1.0f}, 10.0f);
    const auto sc_bp = engine::shapeCastSphere3D(scene, {-35.0f, 0.0f, -30.0f}, 0.5f, {0.0f, 0.0f, 1.0f}, 10.0f, 0xFFFFFFFFu, true, {}, &grid);
    ARU_EXPECT(sc_bf.has_value() && sc_bp.has_value());
    if (sc_bf.has_value() && sc_bp.has_value()) {
        ARU_EXPECT(approxEq(sc_bf->distance, sc_bp->distance, 1e-3f));
    }

    // ContactTracker lifecycle: Enter -> Stay -> Exit -> Empty + EntityId generation safety.
    auto tracker = engine::ContactTracker{};
    auto events  = std::vector<engine::ContactEvent>{};

    const auto p_pair = std::array<engine::CollisionPair, 1>{
        engine::CollisionPair{.entity_a = ov_a, .entity_b = ov_b, .penetration = 0.2f}
    };
    ARU_EXPECT_EQ(tracker.update(p_pair, events), static_cast<size_t>(1u));
    ARU_EXPECT_EQ(events[0].kind, engine::ContactEventKind::Enter);
    ARU_EXPECT_EQ(tracker.activePairCount(), static_cast<size_t>(1u));

    ARU_EXPECT_EQ(tracker.update(p_pair, events), static_cast<size_t>(1u));
    ARU_EXPECT_EQ(events[0].kind, engine::ContactEventKind::Stay);

    // Reused slot with bumped generation must emit Exit (old) + Enter (new).
    const auto ov_b_v2 = engine::EntityId{.index = ov_b.index, .generation = ov_b.generation + 1u};
    const auto p_v2    = std::array<engine::CollisionPair, 1>{
        engine::CollisionPair{.entity_a = ov_a, .entity_b = ov_b_v2, .penetration = 0.2f}
    };
    ARU_EXPECT_EQ(tracker.update(p_v2, events), static_cast<size_t>(2u));
    auto saw_exit  = false;
    auto saw_enter = false;
    for (const auto& ev : events) {
        if (ev.kind == engine::ContactEventKind::Exit) {
            saw_exit = true;
        }
        if (ev.kind == engine::ContactEventKind::Enter) {
            saw_enter = true;
        }
    }
    ARU_EXPECT(saw_exit && saw_enter);

    ARU_EXPECT_EQ(tracker.update({}, events), static_cast<size_t>(1u));
    ARU_EXPECT_EQ(events[0].kind, engine::ContactEventKind::Exit);
    ARU_EXPECT_EQ(tracker.activePairCount(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(tracker.update({}, events), static_cast<size_t>(0u));
}

ARU_TEST("engine.EventBus publish, drain, subscribe, and re-entrant unsubscribe") {
    struct ScoreEv {
        int32_t delta{0};
    };
    struct TagEv {
        uint32_t id{0u};
    };
    struct ListenerState {
        engine::EventBus*           bus{nullptr};
        engine::EventSubscriptionId self_id{engine::invalid_event_subscription_id};
        int32_t                     sum{0};
        uint32_t                    calls{0u};
        bool                        republish_once{false};
    };

    const auto self_unsub_cb = [](const ScoreEv& ev, void* user_data) {
        auto* st = static_cast<ListenerState*>(user_data);
        st->sum += ev.delta;
        ++st->calls;
        if (st->republish_once) {
            st->republish_once = false;
            static_cast<void>(st->bus->unsubscribe<ScoreEv>(st->self_id));
            st->bus->publish(ScoreEv{.delta = 99});
        }
    };
    const auto sibling_cb = [](const ScoreEv& ev, void* user_data) {
        auto* st = static_cast<ListenerState*>(user_data);
        st->sum += ev.delta;
        ++st->calls;
    };

    auto bus = engine::EventBus{};
    ARU_EXPECT_EQ(bus.subscribe<ScoreEv>(nullptr), engine::invalid_event_subscription_id);

    auto st_a = ListenerState{.bus = &bus, .republish_once = true};
    auto st_b = ListenerState{.bus = &bus};
    st_a.self_id = bus.subscribe<ScoreEv>(self_unsub_cb, &st_a);
    const auto id_b = bus.subscribe<ScoreEv>(sibling_cb, &st_b);
    ARU_EXPECT(st_a.self_id != engine::invalid_event_subscription_id && id_b != engine::invalid_event_subscription_id);
    ARU_EXPECT_EQ(bus.subscriberCount<ScoreEv>(), static_cast<size_t>(2u));

    // Re-entrant publish + self-unsubscribe inside callback must not crash, dangle, or skip sibling.
    bus.publish(ScoreEv{.delta = 10});
    ARU_EXPECT_EQ(st_a.calls, uint32_t{1u});
    ARU_EXPECT_EQ(st_a.sum, int32_t{10});
    ARU_EXPECT_EQ(st_b.calls, uint32_t{2u});
    ARU_EXPECT_EQ(st_b.sum, int32_t{109});
    ARU_EXPECT_EQ(bus.subscriberCount<ScoreEv>(), static_cast<size_t>(1u));
    ARU_EXPECT_EQ(bus.queuedCount<ScoreEv>(), static_cast<size_t>(2u));

    // enqueue + emitImmediate + cross-channel counts.
    bus.enqueue(TagEv{.id = 7u});
    ARU_EXPECT_EQ(bus.channelCount(), static_cast<size_t>(2u));
    ARU_EXPECT_EQ(bus.totalQueuedCount(), static_cast<size_t>(3u));
    bus.emitImmediate(ScoreEv{.delta = 5});
    ARU_EXPECT_EQ(st_b.calls, uint32_t{3u});
    ARU_EXPECT_EQ(st_b.sum, int32_t{114});
    ARU_EXPECT_EQ(bus.queuedCount<ScoreEv>(), static_cast<size_t>(2u));

    // drain allows re-publishing without corrupting iteration.
    auto drained_sum = int32_t{0};
    const auto drained_n = bus.drain<ScoreEv>([&](const ScoreEv& ev) {
        drained_sum += ev.delta;
        if (ev.delta == 10) {
            bus.enqueue(ScoreEv{.delta = 1});
        }
    });
    ARU_EXPECT_EQ(drained_n, static_cast<size_t>(2u));
    ARU_EXPECT_EQ(drained_sum, int32_t{109});
    ARU_EXPECT_EQ(bus.queuedCount<ScoreEv>(), static_cast<size_t>(1u));
    ARU_EXPECT_EQ(bus.events<ScoreEv>()[0].delta, int32_t{1});

    bus.clear<ScoreEv>();
    ARU_EXPECT_EQ(bus.queuedCount<ScoreEv>(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(bus.queuedCount<TagEv>(), static_cast<size_t>(1u));
    bus.clearAll();
    ARU_EXPECT_EQ(bus.totalQueuedCount(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(bus.subscriberCount<ScoreEv>(), static_cast<size_t>(1u));
    ARU_EXPECT(bus.unsubscribe<ScoreEv>(id_b));
    ARU_EXPECT(!bus.unsubscribe<ScoreEv>(id_b));
    bus.reset();
    ARU_EXPECT_EQ(bus.channelCount(), static_cast<size_t>(0u));
}

ARU_TEST("engine.Prefab ARUCSN instancing, hierarchy remapping, behavior remapping, and subtree capture") {
    constexpr auto prefab_text = std::string_view{
        "ARUCSN 1\n"
        "[scene]\n"
        "name = Turret\n"
        "[entity 1]\n"
        "name = Base\n"
        "parent = 0\n"
        "transform.pos = 0, 1, 0\n"
        "transform.rot = 0, 0, 0\n"
        "transform.scale = 1, 1, 1\n"
        "mesh.kind = Cube\n"
        "collider.shape = Aabb3D\n"
        "collider.extents = 0.5, 0.5, 0.5\n"
        "[entity 2]\n"
        "name = Barrel\n"
        "parent = 1\n"
        "transform.pos = 0, 0.5, 1\n"
        "transform.rot = 0, 0, 0\n"
        "transform.scale = 0.5, 0.5, 1.5\n"
        "mesh.kind = Pyramid\n"
        "[behavior_node 1]\n"
        "kind = OnTick\n"
        "[behavior_node 2]\n"
        "kind = RotateEntity\n"
        "target = 2\n"
        "vec = 0, 1, 0\n"
        "scalarA = 1.0\n"
        "[behavior_edge]\n"
        "from = 1\n"
        "to = 2\n"
    };

    const auto prefab_res = engine::makePrefabFromText(prefab_text);
    ARU_EXPECT(prefab_res.has_value());
    if (!prefab_res.has_value()) {
        return;
    }

    auto scene = engine::Scene{};
    const auto parent_anchor = scene.createEntity("Anchor");
    scene.transforms().get(parent_anchor)->position = {10.0f, 0.0f, 0.0f};

    const auto inst1 = engine::instantiatePrefab(scene, *prefab_res, engine::PrefabInstantiateDesc{
        .position_offset  = {2.0f, 0.0f, 0.0f},
        .scale_multiplier = {2.0f, 2.0f, 2.0f},
        .parent_entity    = parent_anchor,
        .name_prefix      = "T1_",
        .include_behavior = true
    });
    const auto inst2 = engine::instantiatePrefab(scene, *prefab_res, engine::PrefabInstantiateDesc{
        .position_offset  = {-4.0f, 0.0f, 3.0f},
        .name_prefix      = "T2_",
        .include_behavior = true
    });
    ARU_EXPECT(inst1.has_value() && inst2.has_value());
    if (!inst1.has_value() || !inst2.has_value()) {
        return;
    }
    ARU_EXPECT_EQ(inst1->spawned_entities.size(), static_cast<size_t>(2u));
    ARU_EXPECT_EQ(inst2->spawned_entities.size(), static_cast<size_t>(2u));
    ARU_EXPECT_EQ(scene.behaviorGraph().nodeCount(), static_cast<size_t>(4u));
    ARU_EXPECT_EQ(scene.behaviorGraph().edgeCount(), static_cast<size_t>(2u));

    // Verify hierarchy & world transform composition.
    const auto t1_base   = scene.findEntityByName("T1_Base");
    const auto t1_barrel = scene.findEntityByName("T1_Barrel");
    const auto t2_barrel = scene.findEntityByName("T2_Barrel");
    ARU_EXPECT(t1_base.isValid() && t1_barrel.isValid() && t2_barrel.isValid());
    ARU_EXPECT_EQ(scene.transforms().get(t1_base)->parent, parent_anchor);
    ARU_EXPECT_EQ(scene.transforms().get(t1_barrel)->parent, t1_base);
    ARU_EXPECT(scene.has<engine::ColliderComponent>(t1_base));
    ARU_EXPECT(vec3ApproxEq(scene.worldPosition(t1_base), {12.0f, 1.0f, 0.0f}));
    ARU_EXPECT(vec3ApproxEq(scene.worldPosition(t1_barrel), {12.0f, 2.0f, 2.0f}));

    // Stepping behavior rotates BOTH spawned barrels independently without affecting Anchor.
    const auto fired = engine::evaluateBehaviorStep(scene, engine::BehaviorInputState{}, 0.5f, 0.5f, false);
    ARU_EXPECT_EQ(fired, uint32_t{2u});
    ARU_EXPECT(approxEq(scene.transforms().get(t1_barrel)->rotation_euler.y, 0.5f));
    ARU_EXPECT(approxEq(scene.transforms().get(t2_barrel)->rotation_euler.y, 0.5f));
    ARU_EXPECT(approxEq(scene.transforms().get(parent_anchor)->rotation_euler.y, 0.0f));

    // Capture subtree -> savePrefabFile -> loadPrefabFile round-trip.
    const auto captured = engine::captureSubtreeAsPrefab(scene, inst2->root_entity, "CapturedTurret");
    ARU_EXPECT(captured.has_value() && !captured->empty());
    if (captured.has_value()) {
        const auto tmp_path = (std::filesystem::temp_directory_path() / "aru_test_prefab_rt.arucsn").string();
        ARU_EXPECT(engine::savePrefabFile(*captured, tmp_path).has_value());
        const auto loaded = engine::loadPrefabFile(tmp_path);
        std::filesystem::remove(tmp_path);
        ARU_EXPECT(loaded.has_value());
        if (loaded.has_value()) {
            auto dst = engine::Scene{};
            const auto inst3 = engine::instantiatePrefab(dst, *loaded);
            ARU_EXPECT(inst3.has_value() && inst3->spawned_entities.size() == 2u);
            ARU_EXPECT_EQ(dst.behaviorGraph().nodeCount(), static_cast<size_t>(2u));
        }
    }

    // Error resilience: invalid text, empty scene, dead parent_entity do not mutate target_scene.
    const auto before_cnt = scene.entityCount();
    ARU_EXPECT(!engine::makePrefabFromText("NOT_ARUCSN").has_value());
    ARU_EXPECT(!engine::makePrefabFromText("ARUCSN 1\n[scene]\nname = Empty\n").has_value());
    const auto dead_parent = engine::EntityId{.index = 999u, .generation = 42u};
    ARU_EXPECT(!engine::instantiatePrefab(scene, *prefab_res, engine::PrefabInstantiateDesc{.parent_entity = dead_parent}).has_value());
    ARU_EXPECT_EQ(scene.entityCount(), before_cnt);
}

ARU_TEST("engine.CameraRig shake trauma decay and 2D/3D smooth follow") {
    // CameraShakeState: clamping, quadratic amplitude, decay, and NaN/negative guards.
    auto shake = engine::CameraShakeState{};
    shake.addTrauma(-0.5f);
    shake.addTrauma(std::numeric_limits<float>::quiet_NaN());
    ARU_EXPECT(approxEq(shake.trauma, 0.0f));
    shake.addTrauma(2.5f);
    ARU_EXPECT(approxEq(shake.trauma, 1.0f));

    const auto s_hi = shake.update(0.016f);
    ARU_EXPECT(math::length(s_hi.offset) > 1.0e-4f);
    ARU_EXPECT(std::isfinite(s_hi.roll_radians));

    for (auto i = 0; i < 80; ++i) {
        static_cast<void>(shake.update(0.016f));
    }
    const auto s_end = shake.update(0.016f);
    ARU_EXPECT(approxEq(shake.trauma, 0.0f));
    ARU_EXPECT(approxEq(math::length(s_end.offset), 0.0f));
    ARU_EXPECT(approxEq(s_end.roll_radians, 0.0f));

    // CameraFollowRig3D: exponential smoothing, look-ahead, drift-free shake.
    auto cam3d = aru::render3d::Camera3D{};
    auto rig3d = engine::CameraFollowRig3D{.target_offset = {0.0f, 0.5f, 0.0f}, .smooth_time = 0.15f, .look_ahead_distance = 0.8f};
    rig3d.reset({0.0f, 0.0f, 0.0f});
    ARU_EXPECT(vec3ApproxEq(rig3d.smoothed_target, {0.0f, 0.5f, 0.0f}));

    rig3d.update(cam3d, {10.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, 0.016f);
    ARU_EXPECT(rig3d.smoothed_target.x > 0.5f && rig3d.smoothed_target.x < 10.0f);
    for (auto i = 0; i < 100; ++i) {
        rig3d.update(cam3d, {10.0f, 0.0f, 0.0f}, {20.0f, 0.0f, 0.0f}, 0.016f);
    }
    // Look-ahead pushes target forward along +X clamped to 0.8f.
    ARU_EXPECT(approxEq(rig3d.smoothed_target.x, 10.8f, 0.05f));

    rig3d.shake.addTrauma(0.9f);
    rig3d.update(cam3d, {10.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, 0.016f);
    ARU_EXPECT(math::length(rig3d.last_shake_offset) > 1.0e-4f);
    for (auto i = 0; i < 80; ++i) {
        rig3d.update(cam3d, {10.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, 0.016f);
    }
    ARU_EXPECT(approxEq(cam3d.target.x, 10.0f, 0.05f));

    // CameraFollowRig2D: convergence, look-ahead, and base rotation + roll shake.
    auto cam2d = aru::render2d::Camera2D{};
    auto rig2d = engine::CameraFollowRig2D{.smooth_time = 0.14f, .look_ahead_distance = 32.0f};
    rig2d.reset({0.0f, 0.0f}, 0.25f);
    for (auto i = 0; i < 90; ++i) {
        rig2d.update(cam2d, {100.0f, -50.0f}, {500.0f, 0.0f}, 0.016f);
    }
    ARU_EXPECT(approxEq(rig2d.smoothed_position.x, 132.0f, 0.5f));
    ARU_EXPECT(approxEq(rig2d.smoothed_position.y, -50.0f, 0.5f));
    ARU_EXPECT(approxEq(cam2d.rotation_radians, 0.25f, 1e-4f));
    rig2d.shake.addTrauma(0.75f);
    rig2d.update(cam2d, {100.0f, -50.0f}, {0.0f, 0.0f}, 0.016f);
    ARU_EXPECT(std::abs(cam2d.rotation_radians - 0.25f) > 1e-5f);
}

ARU_TEST("engine.Pak .arupak build, CRC32 integrity, corruption rejection, and AssetRegistry LIFO mount") {
    // Path normalization & hashing.
    ARU_EXPECT_EQ(engine::normalizeVirtualPath(".\\shaders\\\\mesh3d.spv"), std::string{"shaders/mesh3d.spv"});
    ARU_EXPECT_EQ(engine::normalizeVirtualPath("/assets//icon.png/"), std::string{"assets/icon.png"});
    ARU_EXPECT_EQ(engine::hashVirtualPath("shaders/mesh3d.spv"), engine::hashVirtualPath("./shaders\\mesh3d.spv"));

    // Standard IEEE CRC-32 check vector: "123456789" -> 0xCBF43926.
    constexpr auto check_str = std::string_view{"123456789"};
    const auto check_bytes   = std::span<const std::byte>{reinterpret_cast<const std::byte*>(check_str.data()), check_str.size()};
    ARU_EXPECT_EQ(engine::computeCrc32(check_bytes), uint32_t{0xCBF43926u});

    // Build base bundle with text + SPIR-V payload.
    auto builder = engine::PakBuilder{};
    ARU_EXPECT(builder.addText("config/hello.txt", static_cast<uint32_t>(engine::AssetKind::Text), "BasePayload").has_value());
    // Duplicate normalized path must fail.
    ARU_EXPECT(!builder.addText("./config\\hello.txt", static_cast<uint32_t>(engine::AssetKind::Text), "Dup").has_value());
    const auto dummy_spv = std::array<uint32_t, 3>{0x07230203u, 0x00010600u, 0x00000001u};
    ARU_EXPECT(builder.addBytes("shaders/test.spv", static_cast<uint32_t>(engine::AssetKind::ShaderSpirv), std::as_bytes(std::span{dummy_spv})).has_value());
    ARU_EXPECT_EQ(builder.entryCount(), static_cast<size_t>(2u));

    const auto base_blob = builder.buildToMemory();
    ARU_EXPECT(base_blob.has_value());
    if (!base_blob.has_value()) {
        return;
    }

    // Write/read file round-trip in %TEMP%.
    const auto tmp_pak = (std::filesystem::temp_directory_path() / "aru_test_bundle.arupak").string();
    ARU_EXPECT(builder.writeToFile(tmp_pak).has_value());
    auto file_pak = engine::PakArchive{};
    ARU_EXPECT(file_pak.openFile(tmp_pak).has_value());
    ARU_EXPECT(file_pak.isOpen() && file_pak.entryCount() == static_cast<size_t>(2u));
    const auto spv_words = file_pak.readSpirvWords("./shaders\\test.spv", true);
    ARU_EXPECT(spv_words.has_value() && spv_words->size() == 3u && (*spv_words)[0] == 0x07230203u);
    file_pak.close();
    std::filesystem::remove(tmp_pak);

    // Corruption rejection: invalid magic, truncated buffer, and 1-bit payload flip CRC-32 failure.
    auto bad_pak = engine::PakArchive{};
    ARU_EXPECT(!bad_pak.openMemory(std::vector<std::byte>(16u, std::byte{0u})).has_value());
    auto bad_magic = *base_blob;
    bad_magic[0] = std::byte{'X'};
    ARU_EXPECT(!bad_pak.openMemory(std::move(bad_magic)).has_value());
    auto flipped = *base_blob;
    flipped[34] = static_cast<std::byte>(std::to_integer<uint8_t>(flipped[34]) ^ 0x01u);
    ARU_EXPECT(bad_pak.openMemory(std::move(flipped)).has_value());
    ARU_EXPECT(!bad_pak.readEntry("config/hello.txt", true).has_value());

    // Build patch bundle overriding config/hello.txt and verify LIFO mount priority in AssetRegistry.
    auto patch_builder = engine::PakBuilder{};
    ARU_EXPECT(patch_builder.addText("config/hello.txt", static_cast<uint32_t>(engine::AssetKind::Text), "PatchOverride!").has_value());
    const auto patch_blob = patch_builder.buildToMemory();
    ARU_EXPECT(patch_blob.has_value());
    if (!patch_blob.has_value()) {
        return;
    }

    auto reg = engine::AssetRegistry{};
    ARU_EXPECT(reg.mountPakMemory(*base_blob).has_value());
    ARU_EXPECT_EQ(reg.mountedPakCount(), static_cast<size_t>(1u));
    const auto id_base = reg.loadSync(engine::AssetKind::Text, "config/hello.txt");
    ARU_EXPECT_EQ(reg.status(id_base), engine::AssetStatus::Ready);
    ARU_EXPECT_EQ(reg.text(id_base), std::string_view{"BasePayload"});

    ARU_EXPECT(reg.mountPakMemory(*patch_blob).has_value());
    ARU_EXPECT_EQ(reg.mountedPakCount(), static_cast<size_t>(2u));
    const auto id_patch = reg.loadSync(engine::AssetKind::Text, "config/hello.txt", true);
    ARU_EXPECT_EQ(reg.status(id_patch), engine::AssetStatus::Ready);
    ARU_EXPECT_EQ(reg.text(id_patch), std::string_view{"PatchOverride!"});

    // Unmounted fallback to loose file on disk.
    const auto tmp_txt = (std::filesystem::temp_directory_path() / "aru_test_loose.txt").string();
    ARU_EXPECT(writeTextFile(tmp_txt, "LooseFileData"));
    const auto id_loose = reg.loadSync(engine::AssetKind::Text, tmp_txt);
    ARU_EXPECT_EQ(reg.status(id_loose), engine::AssetStatus::Ready);
    ARU_EXPECT_EQ(reg.text(id_loose), std::string_view{"LooseFileData"});
    std::filesystem::remove(tmp_txt);

    reg.unmountAllPaks();
    ARU_EXPECT_EQ(reg.mountedPakCount(), static_cast<size_t>(0u));
}

ARU_TEST("engine.StressTest long-run ECS, SpatialGrid, Prefab, EventBus, and CameraRig stability") {
    struct PingEvent {
        uint32_t tick{0u};
    };

    constexpr auto prefab_text = std::string_view{
        "ARUCSN 1\n"
        "[scene]\n"
        "name = StressProp\n"
        "[entity 1]\n"
        "name = Body\n"
        "transform.pos = 0, 0.5, 0\n"
        "transform.rot = 0, 0, 0\n"
        "transform.scale = 1, 1, 1\n"
        "collider.shape = Aabb3D\n"
        "collider.extents = 0.5, 0.5, 0.5\n"
        "collider.layer = 2\n"
        "collider.mask = 1\n"
    };
    const auto prefab_res = engine::makePrefabFromText(prefab_text);
    ARU_EXPECT(prefab_res.has_value());
    if (!prefab_res.has_value()) {
        return;
    }

    auto scene  = engine::Scene{};
    auto player = scene.createEntity("Player");
    scene.transforms().get(player)->position = {0.0f, 0.5f, 0.0f};
    static_cast<void>(scene.emplace<engine::ColliderComponent>(player, engine::ColliderComponent{
        .shape        = engine::ColliderShape::Sphere3D,
        .radius       = 0.5f,
        .layer_mask   = 1u,
        .collide_mask = 2u
    }));

    auto grid       = engine::SpatialGrid{4.0f};
    auto tracker    = engine::ContactTracker{};
    auto bus        = engine::EventBus{};
    auto cam        = aru::render3d::Camera3D{};
    auto rig        = engine::CameraFollowRig3D{};
    rig.reset({0.0f, 0.5f, 0.0f});

    auto spawned = std::vector<engine::EntityId>{};
    auto pairs   = std::vector<engine::CollisionPair>{};
    auto events  = std::vector<engine::ContactEvent>{};
    auto handled = uint32_t{0u};
    static_cast<void>(bus.subscribe<PingEvent>([](const PingEvent&, void* ud) {
        ++(*static_cast<uint32_t*>(ud));
    }, &handled));

    constexpr auto dt = 1.0f / 60.0f;
    for (auto tick = uint32_t{0u}; tick < 600u; ++tick) {
        if ((tick % 20u) == 0u) {
            if (spawned.size() >= 8u) {
                for (const auto e : spawned) {
                    ARU_EXPECT(scene.isAlive(e));
                    static_cast<void>(scene.destroyEntity(e));
                    ARU_EXPECT(!scene.isAlive(e));
                }
                spawned.clear();
            }
            const auto ang = static_cast<float>(tick) * 0.25f;
            const auto res = engine::instantiatePrefab(scene, *prefab_res, engine::PrefabInstantiateDesc{
                .position_offset  = {std::cos(ang) * 3.0f, 0.0f, std::sin(ang) * 3.0f},
                .include_behavior = false
            });
            ARU_EXPECT(res.has_value());
            if (res.has_value()) {
                spawned.push_back(res->root_entity);
            }
        }

        grid.rebuild(scene);
        const auto desired = aru::math::Vec3{std::cos(static_cast<float>(tick) * 0.05f) * 4.0f * dt, 0.0f, std::sin(static_cast<float>(tick) * 0.05f) * 4.0f * dt};
        const auto slide   = engine::moveAndSlide3D(scene, player, desired, 3u, 0.005f, &grid);
        grid.rebuild(scene);
        static_cast<void>(grid.collectOverlaps(pairs));
        static_cast<void>(tracker.update(pairs, events));

        if ((tick % 30u) == 0u) {
            bus.publish(PingEvent{.tick = tick});
            rig.shake.addTrauma(0.5f);
        }
        static_cast<void>(bus.drain<PingEvent>([](const PingEvent&) {}));

        const auto p_pos = scene.transforms().get(player)->position;
        rig.update(cam, p_pos, slide.applied_motion / dt, dt);
        ARU_EXPECT(std::isfinite(p_pos.x) && std::isfinite(p_pos.y) && std::isfinite(p_pos.z));
        ARU_EXPECT(std::isfinite(cam.target.x) && std::isfinite(cam.target.y) && std::isfinite(cam.target.z));
    }

    ARU_EXPECT(scene.entityCount() <= static_cast<size_t>(10u));
    ARU_EXPECT_EQ(handled, uint32_t{20u});
}

ARU_TEST("engine.Components Phase 12A SceneEnvironment, ECS components, ARUCSN 1 round-trip, and Prefab remap") {
    // 1. Default SceneEnvironment emits no env.* lines (backwards-compatible).
    {
        auto default_scene = engine::Scene{};
        static_cast<void>(default_scene.createEntity("Plain"));
        const auto text = engine::serializeSceneToArucsn(default_scene, "DefaultEnv");
        ARU_EXPECT(text.find("env.") == std::string::npos);
    }

    // 2. Custom SceneEnvironment + all 8 Phase 12A components round-trip.
    auto src = engine::Scene{};
    src.environment() = engine::SceneEnvironment{
        .clear_color              = {0.12f, 0.16f, 0.24f, 1.0f},
        .shadow_enabled           = false,
        .shadow_ortho_half_extent = 16.5f,
        .shadow_near_plane        = 1.25f,
        .shadow_far_plane         = 64.0f,
        .shadow_depth_bias        = 0.0025f,
        .shadow_strength          = 0.52f,
        .shadow_focus_center      = {2.0f, -1.0f, 3.5f},
        .postfx_enabled           = true,
        .bloom_enabled            = false,
        .fxaa_enabled             = true,
        .bloom_threshold          = 0.90f,
        .bloom_knee               = 0.35f,
        .bloom_intensity          = 0.72f,
        .exposure                 = 1.35f,
        .fxaa_span_max            = 6.0f
    };

    const auto root = src.createEntityWithUid(10u, "Root");
    const auto cam  = src.createEntityWithUid(11u, "Cam");
    static_cast<void>(src.setParent(cam, root));

    static_cast<void>(src.emplace<engine::PointLightComponent>(root, engine::PointLightComponent{
        .color     = {0.2f, 0.8f, 1.0f},
        .intensity = 3.5f,
        .radius    = 12.0f,
        .enabled   = true
    }));
    static_cast<void>(src.emplace<engine::MeshMaterialComponent>(root, engine::MeshMaterialComponent{
        .albedo_texture_path    = "assets/albedo.png",
        .normal_texture_path    = "assets/normal.png",
        .roughness_texture_path = "assets/rough.png",
        .roughness              = 0.42f,
        .metallic               = 0.85f,
        .normal_strength        = 1.25f,
        .uv_scale               = 2.5f,
        .cast_shadow            = false
    }));
    static_cast<void>(src.emplace<engine::ModelComponent>(root, engine::ModelComponent{
        .asset_path             = "assets/hero.glb",
        .albedo_texture_path    = "assets/hero_d.png",
        .normal_texture_path    = "assets/hero_n.png",
        .roughness_texture_path = "assets/hero_r.png",
        .base_color             = {0.9f, 0.8f, 0.7f, 1.0f},
        .roughness              = 0.5f,
        .metallic               = 0.3f,
        .normal_strength        = 0.8f,
        .uv_scale               = 1.5f,
        .animation_clip_index   = 2u,
        .animation_speed        = 1.4f,
        .animation_loop         = false,
        .animation_playing      = true,
        .cast_shadow            = true,
        .visible                = false
    }));
    static_cast<void>(src.emplace<engine::SpriteAnimComponent>(root, engine::SpriteAnimComponent{
        .texture_path = "assets/sheet.png",
        .columns      = 4u,
        .rows         = 2u,
        .inset_uv     = 0.01f,
        .start_frame  = 1u,
        .frame_count  = 6u,
        .fps          = 15.0f,
        .playback     = engine::SpritePlaybackMode::PingPong,
        .speed        = 1.25f,
        .flip_x       = true,
        .flip_y       = false,
        .playing      = true
    }));
    static_cast<void>(src.emplace<engine::TilemapComponent>(root, engine::TilemapComponent{
        .texture_path  = "assets/tiles.png",
        .width         = 3u,
        .height        = 2u,
        .tile_size     = {16.0f, 24.0f},
        .origin        = {-8.0f, 4.0f},
        .atlas_columns = 8u,
        .atlas_rows    = 4u,
        .inset_uv      = 0.005f,
        .sort_layer    = -1.5f,
        .tint          = {0.9f, 1.0f, 0.95f, 0.85f},
        .visible       = true,
        .frustum_cull  = false,
        .tiles         = {1u, 2u, 0u, 4u, 5u, 6u}
    }));
    static_cast<void>(src.emplace<engine::ParticleEmitterComponent>(root, engine::ParticleEmitterComponent{
        .texture_path    = "assets/spark.png",
        .position_jitter = {0.2f, 0.3f, 0.4f},
        .velocity_min    = {-2.0f, 0.5f, -1.5f},
        .velocity_max    = {2.0f, 4.5f, 1.5f},
        .gravity         = {0.0f, -9.8f, 0.0f},
        .drag            = 0.25f,
        .color_start     = {1.0f, 0.9f, 0.2f, 1.0f},
        .color_end       = {1.0f, 0.1f, 0.0f, 0.0f},
        .size_start      = 0.4f,
        .size_end        = 0.02f,
        .aspect          = 2.2f,
        .softness        = 0.6f,
        .lifetime_min    = 0.2f,
        .lifetime_max    = 0.9f,
        .emit_rate       = 48.0f,
        .burst_count     = 16u,
        .shape           = engine::ParticleShapeKind::Spark,
        .additive        = true,
        .emitting        = false,
        .is_2d           = true
    }));
    static_cast<void>(src.emplace<engine::AudioSourceComponent>(root, engine::AudioSourceComponent{
        .clip_path     = "assets/T-KT.mp3",
        .volume        = 0.65f,
        .pitch         = 1.1f,
        .pan           = -0.25f,
        .loop          = true,
        .spatial       = true,
        .play_on_start = true,
        .streaming_bgm = true,
        .min_distance  = 2.0f,
        .max_distance  = 40.0f,
        .rolloff       = 1.5f,
        .attenuation   = aru::audio::AttenuationModel::Exponential
    }));
    static_cast<void>(src.emplace<engine::CameraRigComponent>(cam, engine::CameraRigComponent{
        .mode                = engine::CameraRigMode::Follow2D,
        .target_entity_uid   = src.entityUid(root),
        .target_offset       = {0.5f, 1.5f, -0.5f},
        .smooth_time         = 0.22f,
        .look_ahead_distance = 24.0f,
        .orbit_distance      = 14.0f,
        .orbit_yaw           = 0.75f,
        .orbit_pitch         = 0.32f,
        .shake_decay         = 2.5f,
        .shake_max_offset    = 0.65f,
        .shake_max_angle     = 0.07f,
        .shake_frequency     = 32.0f,
        .enabled             = false
    }));

    const auto text = engine::serializeSceneToArucsn(src, "Phase12ART");
    ARU_EXPECT(text.find("env.clearColor") != std::string::npos);
    ARU_EXPECT(text.find("tilemap.tiles = 1, 2, 0, 4, 5, 6") != std::string::npos);

    auto       dst      = engine::Scene{};
    auto       dst_name = std::string{};
    const auto rt_res   = engine::deserializeSceneFromArucsn(text, dst, &dst_name);
    ARU_EXPECT(rt_res.has_value());
    if (rt_res.has_value()) {
        ARU_EXPECT_EQ(dst_name, std::string{"Phase12ART"});
        ARU_EXPECT(dst.environment() == src.environment());

        const auto dst_root = dst.findEntityByUid(10u);
        const auto dst_cam  = dst.findEntityByUid(11u);
        ARU_EXPECT(dst_root.isValid());
        ARU_EXPECT(dst_cam.isValid());

        const auto* pl = dst.get<engine::PointLightComponent>(dst_root);
        ARU_EXPECT(pl != nullptr);
        if (pl != nullptr) {
            ARU_EXPECT(approxEq(pl->color.y, 0.8f));
            ARU_EXPECT(approxEq(pl->intensity, 3.5f));
            ARU_EXPECT(approxEq(pl->radius, 12.0f));
            ARU_EXPECT(pl->enabled);
        }

        const auto* mat = dst.get<engine::MeshMaterialComponent>(dst_root);
        ARU_EXPECT(mat != nullptr);
        if (mat != nullptr) {
            ARU_EXPECT_EQ(mat->albedo_texture_path, std::string{"assets/albedo.png"});
            ARU_EXPECT_EQ(mat->normal_texture_path, std::string{"assets/normal.png"});
            ARU_EXPECT_EQ(mat->roughness_texture_path, std::string{"assets/rough.png"});
            ARU_EXPECT(approxEq(mat->roughness, 0.42f));
            ARU_EXPECT(approxEq(mat->metallic, 0.85f));
            ARU_EXPECT(approxEq(mat->normal_strength, 1.25f));
            ARU_EXPECT(approxEq(mat->uv_scale, 2.5f));
            ARU_EXPECT(!mat->cast_shadow);
        }

        const auto* mdl = dst.get<engine::ModelComponent>(dst_root);
        ARU_EXPECT(mdl != nullptr);
        if (mdl != nullptr) {
            ARU_EXPECT_EQ(mdl->asset_path, std::string{"assets/hero.glb"});
            ARU_EXPECT_EQ(mdl->animation_clip_index, uint32_t{2u});
            ARU_EXPECT(approxEq(mdl->animation_speed, 1.4f));
            ARU_EXPECT(!mdl->animation_loop);
            ARU_EXPECT(mdl->animation_playing);
            ARU_EXPECT(!mdl->visible);
        }

        const auto* anim = dst.get<engine::SpriteAnimComponent>(dst_root);
        ARU_EXPECT(anim != nullptr);
        if (anim != nullptr) {
            ARU_EXPECT_EQ(anim->texture_path, std::string{"assets/sheet.png"});
            ARU_EXPECT_EQ(anim->columns, uint32_t{4u});
            ARU_EXPECT_EQ(anim->rows, uint32_t{2u});
            ARU_EXPECT_EQ(anim->frame_count, uint32_t{6u});
            ARU_EXPECT_EQ(anim->playback, engine::SpritePlaybackMode::PingPong);
            ARU_EXPECT(anim->flip_x);
            ARU_EXPECT(!anim->flip_y);
        }

        const auto* tm = dst.get<engine::TilemapComponent>(dst_root);
        ARU_EXPECT(tm != nullptr);
        if (tm != nullptr) {
            ARU_EXPECT_EQ(tm->texture_path, std::string{"assets/tiles.png"});
            ARU_EXPECT_EQ(tm->width, uint32_t{3u});
            ARU_EXPECT_EQ(tm->height, uint32_t{2u});
            ARU_EXPECT(approxEq(tm->tile_size.y, 24.0f));
            ARU_EXPECT(approxEq(tm->origin.x, -8.0f));
            ARU_EXPECT(!tm->frustum_cull);
            ARU_EXPECT_EQ(tm->tiles.size(), static_cast<size_t>(6u));
            ARU_EXPECT_EQ(tm->tiles[3], uint32_t{4u});
            ARU_EXPECT_EQ(tm->tiles[5], uint32_t{6u});
        }

        const auto* pe = dst.get<engine::ParticleEmitterComponent>(dst_root);
        ARU_EXPECT(pe != nullptr);
        if (pe != nullptr) {
            ARU_EXPECT_EQ(pe->texture_path, std::string{"assets/spark.png"});
            ARU_EXPECT_EQ(pe->burst_count, uint32_t{16u});
            ARU_EXPECT_EQ(pe->shape, engine::ParticleShapeKind::Spark);
            ARU_EXPECT(pe->additive);
            ARU_EXPECT(!pe->emitting);
            ARU_EXPECT(pe->is_2d);
        }

        const auto* au = dst.get<engine::AudioSourceComponent>(dst_root);
        ARU_EXPECT(au != nullptr);
        if (au != nullptr) {
            ARU_EXPECT_EQ(au->clip_path, std::string{"assets/T-KT.mp3"});
            ARU_EXPECT(approxEq(au->volume, 0.65f));
            ARU_EXPECT(au->spatial);
            ARU_EXPECT(au->streaming_bgm);
            ARU_EXPECT_EQ(au->attenuation, aru::audio::AttenuationModel::Exponential);
        }

        const auto* rig = dst.get<engine::CameraRigComponent>(dst_cam);
        ARU_EXPECT(rig != nullptr);
        if (rig != nullptr) {
            ARU_EXPECT_EQ(rig->mode, engine::CameraRigMode::Follow2D);
            ARU_EXPECT_EQ(rig->target_entity_uid, uint64_t{10u});
            ARU_EXPECT(approxEq(rig->smooth_time, 0.22f));
            ARU_EXPECT(approxEq(rig->shake_frequency, 32.0f));
            ARU_EXPECT(!rig->enabled);
        }
    }

    // 3. Prefab capture + instantiate copies all 8 components & remaps CameraRig target UID.
    const auto prefab_res = engine::captureSubtreeAsPrefab(src, root, "RiggedProp");
    ARU_EXPECT(prefab_res.has_value());
    if (prefab_res.has_value()) {
        auto world = engine::Scene{};
        static_cast<void>(world.createEntityWithUid(500u, "Existing"));
        const auto inst_res = engine::instantiatePrefab(world, *prefab_res, engine::PrefabInstantiateDesc{
            .position_offset  = {5.0f, 0.0f, 0.0f},
            .include_behavior = false
        });
        ARU_EXPECT(inst_res.has_value());
        if (inst_res.has_value()) {
            ARU_EXPECT_EQ(inst_res->spawned_entities.size(), static_cast<size_t>(2u));
            const auto spawned_root    = inst_res->root_entity;
            const auto spawned_root_uid = world.entityUid(spawned_root);
            ARU_EXPECT(spawned_root_uid != 10u);
            ARU_EXPECT(world.has<engine::PointLightComponent>(spawned_root));
            ARU_EXPECT(world.has<engine::MeshMaterialComponent>(spawned_root));
            ARU_EXPECT(world.has<engine::ModelComponent>(spawned_root));
            ARU_EXPECT(world.has<engine::SpriteAnimComponent>(spawned_root));
            ARU_EXPECT(world.has<engine::TilemapComponent>(spawned_root));
            ARU_EXPECT(world.has<engine::ParticleEmitterComponent>(spawned_root));
            ARU_EXPECT(world.has<engine::AudioSourceComponent>(spawned_root));

            auto found_rig = false;
            for (const auto e : inst_res->spawned_entities) {
                if (const auto* rig = world.get<engine::CameraRigComponent>(e)) {
                    found_rig = true;
                    ARU_EXPECT_EQ(rig->target_entity_uid, spawned_root_uid);
                }
            }
            ARU_EXPECT(found_rig);
        }
    }

    // 4. Scene::swap() and Scene::clear() handle SceneEnvironment.
    {
        auto swapped = engine::Scene{};
        swapped.swap(dst);
        ARU_EXPECT(swapped.environment() == src.environment());
        ARU_EXPECT(dst.environment() == engine::SceneEnvironment{});
        swapped.clear();
        ARU_EXPECT(swapped.environment() == engine::SceneEnvironment{});
    }

    // 5. Transactional rejection of invalid enums, oversized tilemaps, and bad env.* values.
    {
        auto guarded = engine::Scene{};
        static_cast<void>(guarded.createEntityWithUid(77u, "Keep"));
        guarded.environment().exposure = 2.0f;

        const auto expect_rejected = [&aruTestCtx, &guarded](std::string_view bad_text) {
            const auto res = engine::deserializeSceneFromArucsn(bad_text, guarded, nullptr);
            ARU_EXPECT(!res.has_value());
            ARU_EXPECT_EQ(guarded.entityCount(), static_cast<size_t>(1u));
            ARU_EXPECT(approxEq(guarded.environment().exposure, 2.0f));
        };

        expect_rejected("ARUCSN 1\n[entity 1]\nname = Bad\nspriteAnim.playback = Bounce\n");
        expect_rejected("ARUCSN 1\n[entity 1]\nname = Bad\nparticle.shape = Star\n");
        expect_rejected("ARUCSN 1\n[entity 1]\nname = Bad\naudio.attenuation = Cubic\n");
        expect_rejected("ARUCSN 1\n[entity 1]\nname = Bad\ncameraRig.mode = FreeCam\n");
        expect_rejected("ARUCSN 1\n[entity 1]\nname = Bad\ntilemap.width = 2000\n");
        expect_rejected("ARUCSN 1\n[entity 1]\nname = Bad\ntilemap.width = 300\ntilemap.height = 300\n");
        expect_rejected("ARUCSN 1\n[scene]\nname = Bad\nenv.exposure = nan\n");
        expect_rejected("ARUCSN 1\n[scene]\nname = Bad\nenv.shadowEnabled = maybe\n");
        expect_rejected("ARUCSN 1\n[scene]\nname = Bad\nenv.unknownKey = 1\n");
    }
}

ARU_TEST("engine.Runtime Phase 12B SceneRuntime bind, fixedStep, recordFrame, resize, and clean GPU teardown") {
    namespace win = aru::windowing;
    namespace gfx = aru::graphics;

    const auto resolve_shader_dir = []() -> std::string {
        const auto candidates = std::array<std::string_view, 5>{
            "shaders",
            "../shaders",
            "../../shaders",
            "build/gcc-x64-debug/shaders",
            "build/gcc-x64-release/shaders"
        };
        for (const auto cand : candidates) {
            auto ec = std::error_code{};
            if (std::filesystem::exists(std::filesystem::path{cand} / "mesh3d.spv", ec) && !ec) {
                return std::string{cand};
            }
        }
        return std::string{"shaders"};
    };

    const auto resolve_asset_base_dir = []() -> std::string {
        const auto candidates = std::array<std::string_view, 4>{
            ".",
            "..",
            "../..",
            "../../.."
        };
        for (const auto cand : candidates) {
            auto ec = std::error_code{};
            if (std::filesystem::exists(std::filesystem::path{cand} / "assets" / "icon.png", ec) && !ec) {
                return std::string{cand};
            }
        }
        return {};
    };

    const auto shader_dir     = resolve_shader_dir();
    const auto asset_base_dir = resolve_asset_base_dir();

    // Build data-driven Phase 12A/12B scene covering all core components.
    auto scene = engine::Scene{};
    scene.environment() = engine::SceneEnvironment{
        .clear_color              = {0.06f, 0.08f, 0.14f, 1.0f},
        .shadow_enabled           = true,
        .shadow_ortho_half_extent = 12.0f,
        .shadow_near_plane        = 0.5f,
        .shadow_far_plane         = 40.0f,
        .shadow_depth_bias        = 0.002f,
        .shadow_strength          = 0.65f,
        .shadow_focus_center      = {0.0f, 0.0f, 0.0f},
        .postfx_enabled           = true,
        .bloom_enabled            = true,
        .fxaa_enabled             = true,
        .bloom_threshold          = 0.85f,
        .bloom_knee               = 0.35f,
        .bloom_intensity          = 0.5f,
        .exposure                 = 1.1f,
        .fxaa_span_max            = 8.0f
    };

    const auto floor_ent = scene.createEntityWithUid(100u, "Floor");
    if (auto* tr = scene.transforms().get(floor_ent)) {
        tr->position = {0.0f, -1.0f, 0.0f};
        tr->scale    = {8.0f, 1.0f, 8.0f};
    }
    ARU_EXPECT(scene.addMeshRenderer(floor_ent, engine::MeshRendererComponent{
        .mesh_kind = engine::PrimitiveMeshKind::Plane,
        .color     = {0.45f, 0.52f, 0.64f, 1.0f},
        .visible   = true
    }));
    static_cast<void>(scene.emplace<engine::MeshMaterialComponent>(floor_ent, engine::MeshMaterialComponent{
        .albedo_texture_path = "assets/icon.png",
        .roughness           = 0.65f,
        .metallic            = 0.1f,
        .normal_strength     = 1.0f,
        .uv_scale            = 2.0f,
        .cast_shadow         = true
    }));

    const auto hero_ent = scene.createEntityWithUid(101u, "HeroCube");
    if (auto* tr = scene.transforms().get(hero_ent)) {
        tr->position = {0.0f, 0.5f, 0.0f};
    }
    ARU_EXPECT(scene.addMeshRenderer(hero_ent, engine::MeshRendererComponent{
        .mesh_kind  = engine::PrimitiveMeshKind::Cube,
        .color      = {0.9f, 0.55f, 0.25f, 1.0f},
        .visible    = true,
        .spin_speed = 1.0f
    }));

    const auto cam_ent = scene.createEntityWithUid(102u, "MainCamera");
    if (auto* tr = scene.transforms().get(cam_ent)) {
        tr->position = {0.0f, 3.0f, 7.0f};
    }
    ARU_EXPECT(scene.addCamera(cam_ent, engine::CameraComponent{
        .fov_y_radians = 0.78539816f,
        .near_plane    = 0.1f,
        .far_plane     = 120.0f,
        .primary       = true
    }));
    static_cast<void>(scene.emplace<engine::CameraRigComponent>(cam_ent, engine::CameraRigComponent{
        .mode                = engine::CameraRigMode::Follow3D,
        .target_entity_uid   = scene.entityUid(hero_ent),
        .target_offset       = {0.0f, 0.5f, 0.0f},
        .smooth_time         = 0.12f,
        .look_ahead_distance = 0.5f,
        .orbit_distance      = 7.0f,
        .orbit_yaw           = 0.35f,
        .orbit_pitch         = 0.30f,
        .shake_decay         = 2.0f,
        .shake_max_offset    = 0.25f,
        .shake_max_angle     = 0.04f,
        .shake_frequency     = 24.0f,
        .enabled             = true
    }));

    const auto sun_ent = scene.createEntityWithUid(103u, "SunLight");
    ARU_EXPECT(scene.addLight(sun_ent, engine::LightComponent{
        .direction    = {-0.45f, -0.82f, -0.35f},
        .intensity    = 1.25f,
        .sky_color    = {0.34f, 0.44f, 0.62f, 1.0f},
        .ground_color = {0.11f, 0.10f, 0.14f, 1.0f},
        .enabled      = true
    }));

    const auto pt_ent = scene.createEntityWithUid(104u, "WarmPointLight");
    if (auto* tr = scene.transforms().get(pt_ent)) {
        tr->position = {2.0f, 2.0f, 1.5f};
    }
    static_cast<void>(scene.emplace<engine::PointLightComponent>(pt_ent, engine::PointLightComponent{
        .color     = {1.0f, 0.65f, 0.25f},
        .intensity = 4.0f,
        .radius    = 10.0f,
        .enabled   = true
    }));

    const auto sprite_ent = scene.createEntityWithUid(105u, "AnimatedSprite");
    if (auto* tr = scene.transforms().get(sprite_ent)) {
        tr->position = {0.0f, 0.0f, 0.0f};
    }
    ARU_EXPECT(scene.addSpriteRenderer(sprite_ent, engine::SpriteRendererComponent{
        .size             = {64.0f, 64.0f},
        .origin           = {0.5f, 0.5f},
        .color            = {1.0f, 1.0f, 1.0f, 1.0f},
        .sort_layer       = 1.0f,
        .use_icon_texture = true,
        .visible          = true
    }));
    static_cast<void>(scene.emplace<engine::SpriteAnimComponent>(sprite_ent, engine::SpriteAnimComponent{
        .texture_path = "assets/icon.png",
        .columns      = 2u,
        .rows         = 2u,
        .inset_uv     = 0.01f,
        .start_frame  = 0u,
        .frame_count  = 4u,
        .fps          = 8.0f,
        .playback     = engine::SpritePlaybackMode::Loop,
        .speed        = 1.0f,
        .flip_x       = false,
        .flip_y       = false,
        .playing      = true
    }));

    const auto tilemap_ent = scene.createEntityWithUid(106u, "TileStrip");
    static_cast<void>(scene.emplace<engine::TilemapComponent>(tilemap_ent, engine::TilemapComponent{
        .texture_path  = "assets/icon.png",
        .width         = 4u,
        .height        = 2u,
        .tile_size     = {32.0f, 32.0f},
        .origin        = {-64.0f, -32.0f},
        .atlas_columns = 2u,
        .atlas_rows    = 2u,
        .inset_uv      = 0.01f,
        .sort_layer    = -1.0f,
        .tint          = {1.0f, 1.0f, 1.0f, 1.0f},
        .visible       = true,
        .frustum_cull  = true,
        .tiles         = {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}
    }));

    const auto emitter_ent = scene.createEntityWithUid(107u, "Sparks");
    if (auto* tr = scene.transforms().get(emitter_ent)) {
        tr->position = {0.0f, 1.0f, 0.0f};
    }
    static_cast<void>(scene.emplace<engine::ParticleEmitterComponent>(emitter_ent, engine::ParticleEmitterComponent{
        .texture_path    = "",
        .position_jitter = {0.2f, 0.2f, 0.2f},
        .velocity_min    = {-1.0f, 0.5f, -1.0f},
        .velocity_max    = {1.0f, 2.5f, 1.0f},
        .gravity         = {0.0f, -4.0f, 0.0f},
        .drag            = 0.1f,
        .color_start     = {1.0f, 0.9f, 0.4f, 1.0f},
        .color_end       = {1.0f, 0.2f, 0.0f, 0.0f},
        .size_start      = 0.25f,
        .size_end        = 0.05f,
        .aspect          = 1.5f,
        .softness        = 0.5f,
        .lifetime_min    = 0.4f,
        .lifetime_max    = 1.2f,
        .emit_rate       = 20.0f,
        .burst_count     = 8u,
        .shape           = engine::ParticleShapeKind::Spark,
        .additive        = true,
        .emitting        = true,
        .is_2d           = false
    }));

    const auto audio_ent = scene.createEntityWithUid(108u, "Music");
    static_cast<void>(scene.emplace<engine::AudioSourceComponent>(audio_ent, engine::AudioSourceComponent{
        .clip_path     = "assets/T-KT.mp3",
        .volume        = 0.5f,
        .pitch         = 1.0f,
        .pan           = 0.0f,
        .loop          = true,
        .spatial       = false,
        .play_on_start = true,
        .streaming_bgm = true,
        .min_distance  = 1.0f,
        .max_distance  = 50.0f,
        .rolloff       = 1.0f,
        .attenuation   = aru::audio::AttenuationModel::Inverse
    }));

    constexpr auto max_frames_in_flight = uint32_t{2u};

    auto ctx_res = win::createContext();
    ARU_EXPECT(ctx_res.has_value());
    if (!ctx_res.has_value()) {
        return;
    }
    auto  ctx_owner = std::move(ctx_res.value());
    auto& ctx       = *ctx_owner;

    auto win_res = ctx.createWindow(win::WindowDesc{
        .title  = "ArunimestaRuntimeTestHidden",
        .extent = win::WindowExtent{640u, 360u},
        .flags  = base::Flags<win::WindowFlag>{win::WindowFlag::Resizable}
    });
    ARU_EXPECT(win_res.has_value());
    if (!win_res.has_value()) {
        return;
    }
    auto  win_owner = std::move(win_res.value());
    auto& window    = *win_owner;

    // Inner scope guarantees Vulkan objects are destroyed before Context.
    {
        auto inst_res = gfx::createInstance(gfx::InstanceDesc{
            .application_name          = "ArunimestaRuntimeTests",
            .validation                = gfx::ValidationMode::Enabled,
            .require_validation        = false,
            .enable_surface_extensions = true
        });
        ARU_EXPECT(inst_res.has_value());
        if (!inst_res.has_value()) {
            return;
        }
        auto  inst_owner = std::move(inst_res.value());
        auto& inst       = *inst_owner;

        auto surface_res = inst.createSurface(window.nativeSurfaceHandle());
        ARU_EXPECT(surface_res.has_value());
        if (!surface_res.has_value()) {
            return;
        }
        auto  surface_owner = std::move(surface_res.value());
        auto& surface       = *surface_owner;

        const auto adapter_res = inst.selectBestAdapter(gfx::AdapterPreference::HighPerformance, &surface);
        ARU_EXPECT(adapter_res.has_value());
        if (!adapter_res.has_value()) {
            return;
        }

        auto dev_res = inst.createDevice(gfx::DeviceDesc{
            .adapter_index                    = adapter_res.value().get().info().adapter_index,
            .enable_api_14_if_supported       = true,
            .request_dedicated_transfer_queue = true,
            .request_dedicated_compute_queue  = true
        }, &surface);
        ARU_EXPECT(dev_res.has_value());
        if (!dev_res.has_value()) {
            return;
        }
        auto  dev_owner = std::move(dev_res.value());
        auto& device    = *dev_owner;

        const auto gfx_q_res     = device.graphicsQueue();
        const auto present_q_res = device.presentQueue();
        ARU_EXPECT(gfx_q_res.has_value() && present_q_res.has_value());
        if (!gfx_q_res.has_value() || !present_q_res.has_value()) {
            return;
        }
        const auto& graphics_queue = gfx_q_res.value().get();
        const auto& present_queue  = present_q_res.value().get();

        auto swapchain_desc = gfx::SwapchainDesc{
            .desired_extent         = gfx::Extent2D{640u, 360u},
            .preferred_present_mode = gfx::PresentMode::Fifo
        };
        auto swapchain_res = device.createSwapchain(surface, swapchain_desc);
        ARU_EXPECT(swapchain_res.has_value());
        if (!swapchain_res.has_value()) {
            return;
        }
        auto  swapchain_owner = std::move(swapchain_res.value());
        auto& swapchain       = *swapchain_owner;

        auto assets      = engine::AssetRegistry{};
        auto runtime_res = engine::createSceneRuntime(
            device,
            engine::SceneRuntimeDesc{
                .swapchain_format     = swapchain.format(),
                .extent               = swapchain.extent(),
                .max_frames_in_flight = max_frames_in_flight,
                .render_mode          = engine::RuntimeRenderMode::Auto,
                .shader_dir           = shader_dir,
                .asset_base_dir       = asset_base_dir,
                .enable_audio         = true,
                .audio_null_backend   = true,
                .enable_postfx        = true,
                .enable_particles     = true,
                .enable_shadows       = true,
                .enable_profiler      = false
            },
            &assets
        );
        ARU_EXPECT(runtime_res.has_value());
        if (!runtime_res.has_value()) {
            return;
        }
        auto  runtime_owner = std::move(runtime_res.value());
        auto& runtime       = *runtime_owner;

        const auto bind_res = runtime.bindScene(device, scene);
        ARU_EXPECT(bind_res.has_value());
        if (!bind_res.has_value()) {
            static_cast<void>(device.waitIdle());
            runtime.destroy(device);
            return;
        }

        runtime.setAudioMuted(true);
        ARU_EXPECT(runtime.isAudioMuted());
        runtime.setAudioMuted(false);
        ARU_EXPECT(!runtime.isAudioMuted());

        auto timeline_res = device.createTimelineSemaphore(0u);
        ARU_EXPECT(timeline_res.has_value());
        if (!timeline_res.has_value()) {
            static_cast<void>(device.waitIdle());
            runtime.destroy(device);
            return;
        }
        auto  timeline_owner = std::move(timeline_res.value());
        auto& frame_timeline = *timeline_owner;

        auto command_pools      = std::vector<gfx::CommandPoolHandle>{};
        auto command_buffers    = std::vector<gfx::CommandBufferHandle>{};
        auto acquire_semaphores = std::vector<gfx::BinarySemaphoreHandle>{};
        command_pools.reserve(max_frames_in_flight);
        command_buffers.reserve(max_frames_in_flight);
        acquire_semaphores.reserve(max_frames_in_flight);

        for (auto i = uint32_t{0u}; i < max_frames_in_flight; ++i) {
            auto pool_res = device.createCommandPool();
            ARU_EXPECT(pool_res.has_value());
            if (!pool_res.has_value()) {
                static_cast<void>(device.waitIdle());
                runtime.destroy(device);
                return;
            }
            command_pools.push_back(std::move(pool_res.value()));

            auto cmd_res = command_pools.back()->allocateCommandBuffer();
            ARU_EXPECT(cmd_res.has_value());
            if (!cmd_res.has_value()) {
                static_cast<void>(device.waitIdle());
                runtime.destroy(device);
                return;
            }
            command_buffers.push_back(std::move(cmd_res.value()));

            auto sem_res = device.createBinarySemaphore();
            ARU_EXPECT(sem_res.has_value());
            if (!sem_res.has_value()) {
                static_cast<void>(device.waitIdle());
                runtime.destroy(device);
                return;
            }
            acquire_semaphores.push_back(std::move(sem_res.value()));
        }

        auto slot_timeline_values = std::array<uint64_t, max_frames_in_flight>{0u, 0u};
        auto next_timeline_value  = uint64_t{1u};
        auto slot                 = uint32_t{0u};
        auto input                = engine::BehaviorInputState{};

        const auto render_frames = [&](uint32_t count) -> bool {
            auto completed = uint32_t{0u};
            auto retries   = uint32_t{0u};
            while (completed < count) {
                ctx.pollEvents();

                if (slot_timeline_values[slot] > 0u) {
                    const auto wait_res = frame_timeline.wait(slot_timeline_values[slot]);
                    ARU_EXPECT(wait_res.has_value() && wait_res.value());
                    if (!wait_res.has_value() || !wait_res.value()) {
                        return false;
                    }
                }

                const auto acquire_res = swapchain.acquireNextImage(*acquire_semaphores[slot]);
                ARU_EXPECT(acquire_res.has_value());
                if (!acquire_res.has_value()) {
                    return false;
                }

                const auto acquired = acquire_res.value();
                if (acquired.status == gfx::SwapchainStatus::OutOfDate) {
                    if (++retries > 4u) {
                        ARU_EXPECT(false);
                        return false;
                    }
                    static_cast<void>(device.waitIdle());
                    const auto rec_res = swapchain.recreate(swapchain_desc);
                    ARU_EXPECT(rec_res.has_value());
                    if (!rec_res.has_value()) {
                        return false;
                    }
                    const auto notify_res = runtime.onSwapchainChanged(device, swapchain.format(), swapchain.extent());
                    ARU_EXPECT(notify_res.has_value());
                    if (!notify_res.has_value()) {
                        return false;
                    }
                    continue;
                }

                if (completed == 0u) {
                    runtime.addCameraShake(0.25f);
                }
                static_cast<void>(runtime.fixedStep(scene, input, 1.0f / 60.0f));

                const auto render_finished_res = swapchain.renderFinishedSemaphore(acquired.image_index);
                ARU_EXPECT(render_finished_res.has_value());
                if (!render_finished_res.has_value()) {
                    return false;
                }
                const auto& render_finished = render_finished_res.value().get();

                const auto pool_reset = command_pools[slot]->reset();
                ARU_EXPECT(pool_reset.has_value());
                if (!pool_reset.has_value()) {
                    return false;
                }

                const auto& cmd = *command_buffers[slot];
                ARU_EXPECT(cmd.begin(gfx::CommandBufferUsageFlag::OneTimeSubmit).has_value());
                const auto rec_frame_res = runtime.recordFrame(device, cmd, swapchain, acquired.image_index, slot, scene);
                ARU_EXPECT(rec_frame_res.has_value());
                if (!rec_frame_res.has_value()) {
                    return false;
                }
                ARU_EXPECT(cmd.transitionSwapchainImage(swapchain, acquired.image_index, gfx::ImageLayout::ColorAttachment, gfx::ImageLayout::PresentSrc).has_value());
                ARU_EXPECT(cmd.end().has_value());

                const auto signal_value  = next_timeline_value;
                const auto cmd_span      = std::array<const gfx::CommandBuffer*, 1>{&cmd};
                const auto wait_binary   = std::array<gfx::BinarySemaphoreOp, 1>{
                    gfx::BinarySemaphoreOp{
                        .semaphore = acquire_semaphores[slot].get(),
                        .stage     = gfx::PipelineStageFlag::ColorAttachmentOutput
                    }
                };
                const auto signal_binary = std::array<gfx::BinarySemaphoreOp, 1>{
                    gfx::BinarySemaphoreOp{
                        .semaphore = &render_finished,
                        .stage     = gfx::PipelineStageFlag::AllCommands
                    }
                };
                const auto signal_timeline = std::array<gfx::TimelineSemaphoreOp, 1>{
                    gfx::TimelineSemaphoreOp{
                        .semaphore = &frame_timeline,
                        .value     = signal_value,
                        .stage     = gfx::PipelineStageFlag::AllCommands
                    }
                };

                const auto submit_res = graphics_queue.submit(gfx::QueueSubmitDesc{
                    .command_buffers            = std::span{cmd_span},
                    .wait_binary_semaphores     = std::span{wait_binary},
                    .signal_binary_semaphores   = std::span{signal_binary},
                    .signal_timeline_semaphores = std::span{signal_timeline}
                });
                ARU_EXPECT(submit_res.has_value());
                if (!submit_res.has_value()) {
                    return false;
                }

                const auto present_waits = std::array<const gfx::BinarySemaphore*, 1>{&render_finished};
                const auto present_res   = present_queue.present(gfx::QueuePresentDesc{
                    .swapchain       = &swapchain,
                    .image_index     = acquired.image_index,
                    .wait_semaphores = std::span{present_waits}
                });
                ARU_EXPECT(present_res.has_value());
                if (!present_res.has_value()) {
                    return false;
                }

                slot_timeline_values[slot] = signal_value;
                ++next_timeline_value;
                slot = (slot + 1u) % max_frames_in_flight;
                ++completed;
            }
            return true;
        };

        // 1. Render 3 frames at initial swapchain size.
        ARU_EXPECT(render_frames(3u));
        ARU_EXPECT(device.waitIdle().has_value());

        // 2. Recreate swapchain at new size and notify SceneRuntime.
        swapchain_desc.desired_extent = gfx::Extent2D{800u, 450u};
        const auto recreate_res       = swapchain.recreate(swapchain_desc);
        ARU_EXPECT(recreate_res.has_value());
        if (recreate_res.has_value()) {
            const auto resize_res = runtime.onSwapchainChanged(device, swapchain.format(), swapchain.extent());
            ARU_EXPECT(resize_res.has_value());
            if (resize_res.has_value()) {
                // 3. Render 1 more frame after resize.
                ARU_EXPECT(render_frames(1u));
            }
        }
        ARU_EXPECT(device.waitIdle().has_value());

        // 4. Verify runtime statistics from last rendered frame.
        const auto rt_stats = runtime.stats();
        ARU_EXPECT(rt_stats.meshes_rendered > 0u);
        ARU_EXPECT(rt_stats.sprites_rendered > 0u);
        ARU_EXPECT(rt_stats.point_lights_active > 0u);
        ARU_EXPECT(rt_stats.tilemap_tiles_rendered > 0u);
        ARU_EXPECT(rt_stats.postfx_active);
        ARU_EXPECT(rt_stats.camera_rig_active);

        // 5. Clean deterministic GPU teardown and zero-leak verification.
        runtime.destroy(device);
        runtime_owner.reset();
        command_buffers.clear();
        command_pools.clear();
        acquire_semaphores.clear();
        timeline_owner.reset();
        swapchain_owner.reset();

        ARU_EXPECT_EQ(device.imageCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.bufferCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.pipelineCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.shaderCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.samplerCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.bindlessTextureCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.memoryStats().allocation_count, uint64_t{0u});
        ARU_EXPECT_EQ(inst.validationErrorCount(), uint64_t{0u});
        ARU_EXPECT_EQ(inst.validationWarningCount(), uint64_t{0u});
    }
}

ARU_TEST("engine.BehaviorGraph Phase 12C PlayAudio, EmitParticles, SetAnimation, CameraShake, SpawnPrefab, ARUCSN text, and SceneRuntime hooks") {
    namespace win = aru::windowing;
    namespace gfx = aru::graphics;

    // 1. Enum helpers & ARUCSN 1 text round-trip.
    {
        auto kind = engine::BehaviorNodeKind::OnTick;
        ARU_EXPECT(engine::tryParseBehaviorNodeKind("PlayAudio", kind) && kind == engine::BehaviorNodeKind::PlayAudio);
        ARU_EXPECT(engine::tryParseBehaviorNodeKind("EmitParticles", kind) && kind == engine::BehaviorNodeKind::EmitParticles);
        ARU_EXPECT(engine::tryParseBehaviorNodeKind("SetAnimation", kind) && kind == engine::BehaviorNodeKind::SetAnimation);
        ARU_EXPECT(engine::tryParseBehaviorNodeKind("CameraShake", kind) && kind == engine::BehaviorNodeKind::CameraShake);
        ARU_EXPECT(engine::tryParseBehaviorNodeKind("SpawnPrefab", kind) && kind == engine::BehaviorNodeKind::SpawnPrefab);
        ARU_EXPECT(!engine::isBehaviorTrigger(engine::BehaviorNodeKind::PlayAudio));
        ARU_EXPECT(!engine::isBehaviorTrigger(engine::BehaviorNodeKind::EmitParticles));
        ARU_EXPECT(!engine::isBehaviorTrigger(engine::BehaviorNodeKind::SetAnimation));
        ARU_EXPECT(!engine::isBehaviorTrigger(engine::BehaviorNodeKind::CameraShake));
        ARU_EXPECT(!engine::isBehaviorTrigger(engine::BehaviorNodeKind::SpawnPrefab));
        ARU_EXPECT_EQ(engine::behaviorNodeKindName(engine::BehaviorNodeKind::PlayAudio), std::string_view{"PlayAudio"});
        ARU_EXPECT_EQ(engine::behaviorNodeKindName(engine::BehaviorNodeKind::SpawnPrefab), std::string_view{"SpawnPrefab"});

        auto  src   = engine::Scene{};
        auto& graph = src.behaviorGraph();
        const auto n_plain = graph.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::CameraShake, .scalar_a = 0.6f});
        const auto n_audio = graph.addNode(engine::BehaviorNode{
            .kind              = engine::BehaviorNodeKind::PlayAudio,
            .target_entity_uid = 10u,
            .scalar_a          = 0.8f,
            .scalar_b          = 1.2f,
            .string_param      = "assets/sfx/boom.wav"
        });
        ARU_EXPECT(graph.connect(n_plain, n_audio)); // action chaining is valid in BehaviorGraph DAG
        const auto text = engine::serializeSceneToArucsn(src, "Phase12C");
        ARU_EXPECT(text.find("text = assets/sfx/boom.wav") != std::string::npos);

        auto       dst = engine::Scene{};
        const auto res = engine::deserializeSceneFromArucsn(text, dst, nullptr);
        ARU_EXPECT(res.has_value());
        if (res.has_value()) {
            const auto* loaded_plain = dst.behaviorGraph().findNode(n_plain);
            const auto* loaded_audio = dst.behaviorGraph().findNode(n_audio);
            ARU_EXPECT(loaded_plain != nullptr && loaded_plain->string_param.empty());
            ARU_EXPECT(loaded_audio != nullptr && loaded_audio->string_param == "assets/sfx/boom.wav");
            ARU_EXPECT(approxEq(loaded_audio->scalar_a, 0.8f));
            ARU_EXPECT(approxEq(loaded_audio->scalar_b, 1.2f));
        }
    }

    // 2. Headless evaluation with custom BehaviorRuntimeHooks & fallback behavior.
    {
        auto scene = engine::Scene{};
        const auto ent = scene.createEntityWithUid(50u, "Actor");
        static_cast<void>(scene.emplace<engine::AudioSourceComponent>(ent, engine::AudioSourceComponent{.clip_path = "assets/T-KT.mp3"}));
        static_cast<void>(scene.emplace<engine::ParticleEmitterComponent>(ent, engine::ParticleEmitterComponent{.burst_count = 12u}));
        static_cast<void>(scene.emplace<engine::SpriteAnimComponent>(ent, engine::SpriteAnimComponent{.start_frame = 0u, .frame_count = 2u, .speed = 1.0f, .playing = false}));
        static_cast<void>(scene.emplace<engine::ModelComponent>(ent, engine::ModelComponent{.animation_clip_index = 0u, .animation_speed = 1.0f, .animation_playing = false}));

        auto&      graph    = scene.behaviorGraph();
        const auto n_play   = graph.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::OnPlay});
        const auto n_audio  = graph.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::PlayAudio, .target_entity_uid = 50u});
        const auto n_part   = graph.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::EmitParticles, .target_entity_uid = 50u, .scalar_a = 16.0f});
        const auto n_anim   = graph.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::SetAnimation, .target_entity_uid = 50u, .vec_param = {1.0f, 6.0f, 0.0f}, .scalar_a = 2.0f, .scalar_b = 1.75f});
        const auto n_shake  = graph.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::CameraShake, .scalar_a = 0.5f});
        const auto n_spawn  = graph.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::SpawnPrefab, .target_entity_uid = 50u, .vec_param = {3.0f, 0.0f, 0.0f}});
        ARU_EXPECT(graph.connect(n_play, n_audio));
        ARU_EXPECT(graph.connect(n_play, n_part));
        ARU_EXPECT(graph.connect(n_play, n_anim));
        ARU_EXPECT(graph.connect(n_play, n_shake));
        ARU_EXPECT(graph.connect(n_play, n_spawn));

        struct HookCounters {
            uint32_t audio{0u};
            uint32_t particles{0u};
            uint32_t anim{0u};
            uint32_t shake{0u};
            uint32_t spawn{0u};
        } counters{};

        const auto hooks = engine::BehaviorRuntimeHooks{
            .user_data         = &counters,
            .on_play_audio     = [](void* ud, engine::Scene&, const engine::BehaviorNode&) noexcept { ++static_cast<HookCounters*>(ud)->audio; return true; },
            .on_emit_particles = [](void* ud, engine::Scene&, const engine::BehaviorNode&) noexcept { ++static_cast<HookCounters*>(ud)->particles; return true; },
            .on_set_animation  = [](void* ud, engine::Scene&, const engine::BehaviorNode&) noexcept { ++static_cast<HookCounters*>(ud)->anim; return true; },
            .on_camera_shake   = [](void* ud, engine::Scene&, const engine::BehaviorNode&) noexcept { ++static_cast<HookCounters*>(ud)->shake; return true; },
            .on_spawn_prefab   = [](void* ud, engine::Scene&, const engine::BehaviorNode&) noexcept { ++static_cast<HookCounters*>(ud)->spawn; return true; }
        };

        const auto input = engine::BehaviorInputState{};
        const auto fired = engine::evaluateBehaviorStep(scene, input, 1.0f / 60.0f, 1.0f / 60.0f, true, &hooks);
        ARU_EXPECT_EQ(fired, uint32_t{5u});
        ARU_EXPECT_EQ(counters.audio, uint32_t{1u});
        ARU_EXPECT_EQ(counters.particles, uint32_t{1u});
        ARU_EXPECT_EQ(counters.anim, uint32_t{1u});
        ARU_EXPECT_EQ(counters.shake, uint32_t{1u});
        ARU_EXPECT_EQ(counters.spawn, uint32_t{1u});

        const auto* sa = scene.get<engine::SpriteAnimComponent>(ent);
        ARU_EXPECT(sa != nullptr && sa->start_frame == 2u && sa->frame_count == 6u && approxEq(sa->speed, 1.75f) && sa->playing);
        const auto* md = scene.get<engine::ModelComponent>(ent);
        ARU_EXPECT(md != nullptr && md->animation_clip_index == 2u && approxEq(md->animation_speed, 1.75f) && md->animation_playing);

        // Headless fallback SpawnPrefab clones subtree without mutating BehaviorGraph.
        const auto nodes_before = scene.behaviorGraph().nodeCount();
        const auto fired_no_hook = engine::evaluateBehaviorStep(scene, input, 1.0f / 60.0f, 2.0f / 60.0f, true, nullptr);
        ARU_EXPECT_EQ(fired_no_hook, uint32_t{5u});
        ARU_EXPECT_EQ(scene.entityCount(), static_cast<size_t>(2u));
        ARU_EXPECT_EQ(scene.behaviorGraph().nodeCount(), nodes_before);
    }

    // 3. Live SceneRuntime::fixedStep hook integration on Vulkan + clean teardown.
    {
        const auto resolve_shader_dir = []() -> std::string {
            const auto candidates = std::array<std::string_view, 5>{
                "shaders", "../shaders", "../../shaders", "build/gcc-x64-debug/shaders", "build/gcc-x64-release/shaders"
            };
            for (const auto cand : candidates) {
                auto ec = std::error_code{};
                if (std::filesystem::exists(std::filesystem::path{cand} / "mesh3d.spv", ec) && !ec) {
                    return std::string{cand};
                }
            }
            return std::string{"shaders"};
        };

        auto scene = engine::Scene{};
        const auto prop = scene.createEntityWithUid(200u, "SphereProp");
        ARU_EXPECT(scene.addMeshRenderer(prop, engine::MeshRendererComponent{.mesh_kind = engine::PrimitiveMeshKind::Sphere}));
        const auto em = scene.createEntityWithUid(201u, "BurstEmitter");
        static_cast<void>(scene.emplace<engine::ParticleEmitterComponent>(em, engine::ParticleEmitterComponent{.burst_count = 0u, .shape = engine::ParticleShapeKind::Spark, .additive = true, .emitting = false}));
        const auto cam = scene.createEntityWithUid(202u, "MainCam");
        ARU_EXPECT(scene.addCamera(cam, engine::CameraComponent{.primary = true}));
        static_cast<void>(scene.emplace<engine::CameraRigComponent>(cam, engine::CameraRigComponent{.mode = engine::CameraRigMode::Follow3D, .target_entity_uid = 200u, .enabled = true}));
        const auto au = scene.createEntityWithUid(203u, "AudioSrc");
        static_cast<void>(scene.emplace<engine::AudioSourceComponent>(au, engine::AudioSourceComponent{.clip_path = "assets/T-KT.mp3", .play_on_start = false}));
        const auto sp = scene.createEntityWithUid(204u, "AnimSp");
        ARU_EXPECT(scene.addSpriteRenderer(sp, engine::SpriteRendererComponent{}));
        static_cast<void>(scene.emplace<engine::SpriteAnimComponent>(sp, engine::SpriteAnimComponent{.columns = 2u, .rows = 2u, .frame_count = 2u, .playing = false}));

        auto&      g    = scene.behaviorGraph();
        const auto trig = g.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::OnPlay});
        ARU_EXPECT(g.connect(trig, g.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::EmitParticles, .target_entity_uid = 201u, .scalar_a = 20.0f})));
        ARU_EXPECT(g.connect(trig, g.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::CameraShake, .scalar_a = 0.5f})));
        ARU_EXPECT(g.connect(trig, g.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::SetAnimation, .target_entity_uid = 204u, .vec_param = {1.0f, 4.0f, 0.0f}, .scalar_a = 1.0f, .scalar_b = 2.0f})));
        ARU_EXPECT(g.connect(trig, g.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::SpawnPrefab, .target_entity_uid = 200u, .vec_param = {2.0f, 0.0f, 0.0f}})));
        ARU_EXPECT(g.connect(trig, g.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::PlayAudio, .target_entity_uid = 203u})));

        auto ctx_res = win::createContext();
        ARU_EXPECT(ctx_res.has_value());
        if (!ctx_res.has_value()) {
            return;
        }
        auto  ctx_owner = std::move(ctx_res.value());
        auto& ctx       = *ctx_owner;
        auto  win_res   = ctx.createWindow(win::WindowDesc{.title = "Phase 12C Test", .extent = {320u, 180u}, .flags = win::WindowFlag::Resizable});
        ARU_EXPECT(win_res.has_value());
        if (!win_res.has_value()) {
            return;
        }
        auto  win_owner = std::move(win_res.value());
        auto& window    = *win_owner;

        auto inst_res = gfx::createInstance(gfx::InstanceDesc{.application_name = "Phase 12C Runtime Test"});
        ARU_EXPECT(inst_res.has_value());
        if (!inst_res.has_value()) {
            return;
        }
        auto  inst_owner = std::move(inst_res.value());
        auto& inst       = *inst_owner;
        auto  surf_res   = inst.createSurface(window.nativeSurfaceHandle());
        ARU_EXPECT(surf_res.has_value());
        if (!surf_res.has_value()) {
            return;
        }
        auto  surf_owner    = std::move(surf_res.value());
        auto& surface       = *surf_owner;
        auto  adapter_res   = inst.selectBestAdapter(gfx::AdapterPreference::HighPerformance, &surface);
        ARU_EXPECT(adapter_res.has_value());
        if (!adapter_res.has_value()) {
            return;
        }
        auto dev_res = inst.createDevice(gfx::DeviceDesc{.adapter_index = adapter_res->get().info().adapter_index}, &surface);
        ARU_EXPECT(dev_res.has_value());
        if (!dev_res.has_value()) {
            return;
        }
        auto  dev_owner = std::move(dev_res.value());
        auto& device    = *dev_owner;

        auto gq_res = device.graphicsQueue();
        auto pq_res = device.presentQueue();
        ARU_EXPECT(gq_res.has_value() && pq_res.has_value());
        auto swap_res = device.createSwapchain(surface, gfx::SwapchainDesc{.desired_extent = {320u, 180u}});
        ARU_EXPECT(swap_res.has_value());
        auto  swap_owner = std::move(swap_res.value());
        auto& swapchain  = *swap_owner;
        auto  tl_res     = device.createTimelineSemaphore(0u);
        auto  pool_res   = device.createCommandPool();
        auto  sem_res    = device.createBinarySemaphore();
        ARU_EXPECT(tl_res.has_value() && pool_res.has_value() && sem_res.has_value());
        auto  tl_owner   = std::move(tl_res.value());
        auto  pool_owner = std::move(pool_res.value());
        auto  sem_owner  = std::move(sem_res.value());
        auto  cmd_res    = pool_owner->allocateCommandBuffer();
        ARU_EXPECT(cmd_res.has_value());
        auto  cmd_owner  = std::move(cmd_res.value());

        auto rt_res = engine::createSceneRuntime(device, engine::SceneRuntimeDesc{
            .swapchain_format   = swapchain.format(),
            .extent             = swapchain.extent(),
            .max_frames_in_flight = 1u,
            .render_mode        = engine::RuntimeRenderMode::Auto,
            .shader_dir         = resolve_shader_dir(),
            .asset_base_dir     = ".",
            .enable_audio       = true,
            .audio_null_backend = true,
            .enable_postfx      = true,
            .enable_particles   = true,
            .enable_shadows     = true
        });
        ARU_EXPECT(rt_res.has_value());
        if (!rt_res.has_value()) {
            return;
        }
        auto  rt_owner = std::move(rt_res.value());
        auto& runtime  = *rt_owner;
        ARU_EXPECT(runtime.bindScene(device, scene).has_value());

        const auto initial_entities = scene.entityCount();
        const auto input            = engine::BehaviorInputState{};
        const auto actions          = runtime.fixedStep(scene, input, 1.0f / 60.0f);
        ARU_EXPECT(actions >= 4u);
        ARU_EXPECT_EQ(scene.entityCount(), initial_entities + 1u);

        // Record one frame to verify burst particles rendered cleanly.
        const auto acq = swapchain.acquireNextImage(*sem_owner);
        ARU_EXPECT(acq.has_value());
        if (acq.has_value()) {
            const auto rf_res = swapchain.renderFinishedSemaphore(acq->image_index);
            ARU_EXPECT(rf_res.has_value());
            ARU_EXPECT(pool_owner->reset().has_value());
            ARU_EXPECT(cmd_owner->begin(gfx::CommandBufferUsageFlag::OneTimeSubmit).has_value());
            ARU_EXPECT(runtime.recordFrame(device, *cmd_owner, swapchain, acq->image_index, 0u, scene).has_value());
            ARU_EXPECT(cmd_owner->transitionSwapchainImage(swapchain, acq->image_index, gfx::ImageLayout::ColorAttachment, gfx::ImageLayout::PresentSrc).has_value());
            ARU_EXPECT(cmd_owner->end().has_value());

            const auto cmds = std::array<const gfx::CommandBuffer*, 1>{cmd_owner.get()};
            const auto waits = std::array<gfx::BinarySemaphoreOp, 1>{gfx::BinarySemaphoreOp{.semaphore = sem_owner.get(), .stage = gfx::PipelineStageFlag::ColorAttachmentOutput}};
            const auto sigs = std::array<gfx::BinarySemaphoreOp, 1>{gfx::BinarySemaphoreOp{.semaphore = &rf_res->get(), .stage = gfx::PipelineStageFlag::AllCommands}};
            const auto tsigs = std::array<gfx::TimelineSemaphoreOp, 1>{gfx::TimelineSemaphoreOp{.semaphore = tl_owner.get(), .value = 1u, .stage = gfx::PipelineStageFlag::AllCommands}};
            ARU_EXPECT(gq_res->get().submit(gfx::QueueSubmitDesc{.command_buffers = cmds, .wait_binary_semaphores = waits, .signal_binary_semaphores = sigs, .signal_timeline_semaphores = tsigs}).has_value());
            const auto pwaits = std::array<const gfx::BinarySemaphore*, 1>{&rf_res->get()};
            ARU_EXPECT(pq_res->get().present(gfx::QueuePresentDesc{.swapchain = &swapchain, .image_index = acq->image_index, .wait_semaphores = pwaits}).has_value());
            ARU_EXPECT(device.waitIdle().has_value());
        }

        ARU_EXPECT(runtime.stats().particles_3d_rendered >= 20u);
        runtime.destroy(device);
        rt_owner.reset();
        cmd_owner.reset();
        pool_owner.reset();
        sem_owner.reset();
        tl_owner.reset();
        swap_owner.reset();

        ARU_EXPECT_EQ(device.imageCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.bufferCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.memoryStats().allocation_count, uint64_t{0u});
        ARU_EXPECT_EQ(inst.validationErrorCount(), uint64_t{0u});
        ARU_EXPECT_EQ(inst.validationWarningCount(), uint64_t{0u});
    }
}

int main() {
    return aru::test::runAllTests();
}
