#include "test_harness.hpp"

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <string>
#include <string_view>
#include <type_traits>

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
        int  initCalls{0};
        int  fixedCalls{0};
        int  updateCalls{0};
        int  renderCalls{0};
        int  shutdownCalls{0};
        bool failInit{false};
        bool exitOnFixed{false};
        bool exitOnUpdate{false};
    };

    [[nodiscard]] base::Result<void> spyInit(void* userState) {
        auto* spy = static_cast<CallbackSpy*>(userState);
        ++spy->initCalls;
        if (spy->failInit) {
            return base::makeUnexpected(base::ErrorCode::InvalidState, "Intentional init failure.");
        }
        return {};
    }

    engine::StepStatus spyFixed(void* userState, float /*fixedDeltaSeconds*/) {
        auto* spy = static_cast<CallbackSpy*>(userState);
        ++spy->fixedCalls;
        return spy->exitOnFixed ? engine::StepStatus::Exit : engine::StepStatus::Continue;
    }

    engine::StepStatus spyUpdate(void* userState, const engine::FrameContext& /*frame*/) {
        auto* spy = static_cast<CallbackSpy*>(userState);
        ++spy->updateCalls;
        return spy->exitOnUpdate ? engine::StepStatus::Exit : engine::StepStatus::Continue;
    }

    [[nodiscard]] base::Result<void> spyRender(void* userState, const engine::FrameContext& /*frame*/) {
        auto* spy = static_cast<CallbackSpy*>(userState);
        ++spy->renderCalls;
        return {};
    }

    void spyShutdown(void* userState) noexcept {
        auto* spy = static_cast<CallbackSpy*>(userState);
        ++spy->shutdownCalls;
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

ARU_TEST("engine.FixedStepClock and StepApp lifecycle") {
    engine::FixedStepClock clock{};
    ARU_EXPECT_EQ(clock.maxSubStepsPerFrame, uint32_t{4u});

    // Non-finite and negative frame deltas are sanitized to 0.0f.
    ARU_EXPECT_EQ(clock.beginFrame(std::numeric_limits<float>::quiet_NaN()), uint32_t{0u});
    ARU_EXPECT_EQ(clock.beginFrame(std::numeric_limits<float>::infinity()), uint32_t{0u});
    ARU_EXPECT_EQ(clock.beginFrame(-std::numeric_limits<float>::infinity()), uint32_t{0u});
    ARU_EXPECT_EQ(clock.beginFrame(-0.25f), uint32_t{0u});
    ARU_EXPECT(approxEq(clock.accumulator, 0.0f));
    ARU_EXPECT(approxEq(static_cast<float>(clock.elapsedSeconds), 0.0f));
    ARU_EXPECT(approxEq(clock.alpha(), 0.0f));
    ARU_EXPECT_EQ(clock.totalFixedSteps, uint64_t{0u});
    ARU_EXPECT_EQ(clock.frameIndex, uint64_t{4u});

    // Large dt (0.5s) is clamped to maxFrameDeltaSeconds (0.1s) and capped to maxSubStepsPerFrame (4).
    const uint32_t steps = clock.beginFrame(0.5f);
    ARU_EXPECT_EQ(steps, clock.maxSubStepsPerFrame);
    ARU_EXPECT_EQ(steps, uint32_t{4u});
    ARU_EXPECT(clock.alpha() >= 0.0f && clock.alpha() <= 1.0f);
    ARU_EXPECT(std::isfinite(clock.alpha()));
    ARU_EXPECT(approxEq(static_cast<float>(clock.elapsedSeconds), clock.maxFrameDeltaSeconds));
    ARU_EXPECT_EQ(clock.totalFixedSteps, uint64_t{4u});

    // Even with a larger maxFrameDeltaSeconds, steps stay capped at 4 and alpha stays in [0, 1].
    clock.reset();
    ARU_EXPECT_EQ(clock.frameIndex, uint64_t{0u});
    ARU_EXPECT_EQ(clock.totalFixedSteps, uint64_t{0u});
    clock.maxFrameDeltaSeconds = 1.0f;
    ARU_EXPECT_EQ(clock.beginFrame(0.5f), uint32_t{4u});
    ARU_EXPECT(clock.alpha() >= 0.0f && clock.alpha() <= 1.0f);

    // StepApp failed init leaves isInitialized() false.
    CallbackSpy failSpy{.failInit = true};
    engine::StepApp failApp{engine::AppCallbacks{
        .onInit      = &spyInit,
        .onFixedTick = &spyFixed,
        .onUpdate    = &spyUpdate,
        .onRender    = &spyRender,
        .onShutdown  = &spyShutdown,
        .userState   = &failSpy
    }};
    const auto failInitRes = failApp.init();
    ARU_EXPECT(!failInitRes.has_value());
    if (!failInitRes.has_value()) {
        ARU_EXPECT_EQ(failInitRes.error().code, base::ErrorCode::InvalidState);
    }
    ARU_EXPECT(!failApp.isInitialized());

    // StepApp full lifecycle.
    CallbackSpy     spy{};
    engine::StepApp app{engine::AppCallbacks{
        .onInit      = &spyInit,
        .onFixedTick = &spyFixed,
        .onUpdate    = &spyUpdate,
        .onRender    = &spyRender,
        .onShutdown  = &spyShutdown,
        .userState   = &spy
    }};

    ARU_EXPECT(!app.isInitialized());
    const auto stepBeforeInit = app.step(1.0f / 60.0f);
    ARU_EXPECT(!stepBeforeInit.has_value());
    if (!stepBeforeInit.has_value()) {
        ARU_EXPECT_EQ(stepBeforeInit.error().code, base::ErrorCode::InvalidState);
    }

    ARU_EXPECT(app.init().has_value());
    ARU_EXPECT(app.isInitialized());
    ARU_EXPECT_EQ(spy.initCalls, 1);

    const auto doubleInit = app.init();
    ARU_EXPECT(!doubleInit.has_value());
    if (!doubleInit.has_value()) {
        ARU_EXPECT_EQ(doubleInit.error().code, base::ErrorCode::InvalidState);
    }
    ARU_EXPECT_EQ(spy.initCalls, 1);

    const auto stepRes = app.step(0.05f);
    ARU_EXPECT(stepRes.has_value());
    if (stepRes.has_value()) {
        ARU_EXPECT_EQ(stepRes.value(), engine::StepStatus::Continue);
    }
    ARU_EXPECT(spy.fixedCalls >= 2);
    ARU_EXPECT_EQ(spy.updateCalls, 1);
    ARU_EXPECT_EQ(spy.renderCalls, 1);

    // Callback returning StepStatus::Exit propagates Exit cleanly.
    spy.exitOnUpdate = true;
    const auto exitUpdateRes = app.step(1.0f / 60.0f);
    ARU_EXPECT(exitUpdateRes.has_value());
    if (exitUpdateRes.has_value()) {
        ARU_EXPECT_EQ(exitUpdateRes.value(), engine::StepStatus::Exit);
    }
    ARU_EXPECT_EQ(spy.updateCalls, 2);
    ARU_EXPECT_EQ(spy.renderCalls, 1);

    spy.exitOnUpdate = false;
    spy.exitOnFixed  = true;
    const auto exitFixedRes = app.step(1.0f / 60.0f);
    ARU_EXPECT(exitFixedRes.has_value());
    if (exitFixedRes.has_value()) {
        ARU_EXPECT_EQ(exitFixedRes.value(), engine::StepStatus::Exit);
    }
    ARU_EXPECT_EQ(spy.updateCalls, 2);
    ARU_EXPECT_EQ(spy.renderCalls, 1);

    app.shutdown();
    ARU_EXPECT(!app.isInitialized());
    ARU_EXPECT_EQ(spy.shutdownCalls, 1);

    // Second shutdown is a safe no-op.
    app.shutdown();
    ARU_EXPECT_EQ(spy.shutdownCalls, 1);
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
    ARU_EXPECT(scene.addMeshRenderer(e0, engine::MeshRendererComponent{.meshKind = engine::PrimitiveMeshKind::Cube}));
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

    const engine::EntityId custom = srcScene.createEntityWithUid(9001u, "CustomRig");
    ARU_EXPECT(srcScene.setParent(custom, pyramid));
    if (auto* tr = srcScene.transforms().get(custom)) {
        tr->position      = {1.25f, -2.5f, 3.75f};
        tr->rotationEuler = {0.35f, -1.15f, 0.65f};
        tr->scale         = {1.5f, 0.75f, 2.25f};
    }
    ARU_EXPECT(srcScene.addMeshRenderer(custom, engine::MeshRendererComponent{
        .meshKind  = engine::PrimitiveMeshKind::Plane,
        .color     = {0.25f, 0.5f, 0.75f, 0.9f},
        .rimColor  = {0.9f, 0.4f, 0.2f, 0.6f},
        .rimPower  = 4.25f,
        .visible   = false,
        .spinSpeed = 1.75f
    }));
    ARU_EXPECT(srcScene.addSpriteRenderer(custom, engine::SpriteRendererComponent{
        .size           = {96.0f, 64.0f},
        .origin         = {0.25f, 0.75f},
        .color          = {0.8f, 0.7f, 0.6f, 0.5f},
        .sortLayer      = 5.5f,
        .useIconTexture = true,
        .visible        = false
    }));
    ARU_EXPECT(srcScene.addCamera(custom, engine::CameraComponent{
        .fovYRadians = 1.05f,
        .nearPlane   = 0.25f,
        .farPlane    = 350.0f,
        .primary     = false
    }));
    ARU_EXPECT(srcScene.addLight(custom, engine::LightComponent{
        .direction   = {-0.2f, -0.9f, 0.3f},
        .intensity   = 2.35f,
        .skyColor    = {0.1f, 0.2f, 0.3f, 1.0f},
        .groundColor = {0.4f, 0.3f, 0.2f, 1.0f},
        .enabled     = false
    }));

    const std::string text = engine::serializeSceneToArucsn(srcScene, "QA RoundTrip");
    ARU_EXPECT(!text.empty());

    engine::Scene dstScene{};
    std::string   dstName{};
    const auto    roundTripRes = engine::deserializeSceneFromArucsn(text, dstScene, &dstName);
    ARU_EXPECT(roundTripRes.has_value());
    if (roundTripRes.has_value()) {
        ARU_EXPECT_EQ(dstName, std::string{"QA RoundTrip"});
        ARU_EXPECT_EQ(dstScene.entityCount(), srcScene.entityCount());

        for (const engine::EntityId srcId : srcScene.entities()) {
            const uint64_t         uid   = srcScene.entityUid(srcId);
            const engine::EntityId dstId = dstScene.findEntityByUid(uid);
            ARU_EXPECT(dstId.isValid());
            if (!dstId.isValid()) {
                continue;
            }
            const auto* srcNameComp = srcScene.names().get(srcId);
            const auto* dstNameComp = dstScene.names().get(dstId);
            ARU_EXPECT(srcNameComp != nullptr && dstNameComp != nullptr && srcNameComp->name == dstNameComp->name);

            const auto* srcTr = srcScene.transforms().get(srcId);
            const auto* dstTr = dstScene.transforms().get(dstId);
            ARU_EXPECT(srcTr != nullptr && dstTr != nullptr);
            if (srcTr != nullptr && dstTr != nullptr) {
                ARU_EXPECT(vec3ApproxEq(srcTr->position, dstTr->position));
                ARU_EXPECT(vec3ApproxEq(srcTr->rotationEuler, dstTr->rotationEuler));
                ARU_EXPECT(vec3ApproxEq(srcTr->scale, dstTr->scale));
                ARU_EXPECT_EQ(srcScene.entityUid(srcTr->parent), dstScene.entityUid(dstTr->parent));
            }
        }

        const engine::EntityId dstCustom = dstScene.findEntityByUid(9001u);
        ARU_EXPECT(dstCustom.isValid());
        const auto* mesh   = dstScene.meshRenderers().get(dstCustom);
        const auto* sprite = dstScene.spriteRenderers().get(dstCustom);
        const auto* camera = dstScene.cameras().get(dstCustom);
        const auto* light  = dstScene.lights().get(dstCustom);
        ARU_EXPECT(mesh != nullptr && sprite != nullptr && camera != nullptr && light != nullptr);
        if (mesh != nullptr) {
            ARU_EXPECT_EQ(mesh->meshKind, engine::PrimitiveMeshKind::Plane);
            ARU_EXPECT(vec4ApproxEq(mesh->color, {0.25f, 0.5f, 0.75f, 0.9f}));
            ARU_EXPECT(vec4ApproxEq(mesh->rimColor, {0.9f, 0.4f, 0.2f, 0.6f}));
            ARU_EXPECT(approxEq(mesh->rimPower, 4.25f));
            ARU_EXPECT(!mesh->visible);
            ARU_EXPECT(approxEq(mesh->spinSpeed, 1.75f));
        }
        if (sprite != nullptr) {
            ARU_EXPECT(vec2ApproxEq(sprite->size, {96.0f, 64.0f}));
            ARU_EXPECT(vec2ApproxEq(sprite->origin, {0.25f, 0.75f}));
            ARU_EXPECT(vec4ApproxEq(sprite->color, {0.8f, 0.7f, 0.6f, 0.5f}));
            ARU_EXPECT(approxEq(sprite->sortLayer, 5.5f));
            ARU_EXPECT(sprite->useIconTexture);
            ARU_EXPECT(!sprite->visible);
        }
        if (camera != nullptr) {
            ARU_EXPECT(approxEq(camera->fovYRadians, 1.05f));
            ARU_EXPECT(approxEq(camera->nearPlane, 0.25f));
            ARU_EXPECT(approxEq(camera->farPlane, 350.0f));
            ARU_EXPECT(!camera->primary);
        }
        if (light != nullptr) {
            ARU_EXPECT(vec3ApproxEq(light->direction, {-0.2f, -0.9f, 0.3f}));
            ARU_EXPECT(approxEq(light->intensity, 2.35f));
            ARU_EXPECT(vec4ApproxEq(light->skyColor, {0.1f, 0.2f, 0.3f, 1.0f}));
            ARU_EXPECT(vec4ApproxEq(light->groundColor, {0.4f, 0.3f, 0.2f, 1.0f}));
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
    engine::Scene          scene{};
    const engine::EntityId ent = scene.createEntityWithUid(100u, "Actor");
    ARU_EXPECT(scene.addMeshRenderer(ent, engine::MeshRendererComponent{
        .meshKind = engine::PrimitiveMeshKind::Cube,
        .color    = {0.1f, 0.2f, 0.3f, 1.0f},
        .visible  = true
    }));
    ARU_EXPECT(scene.addSpriteRenderer(ent, engine::SpriteRendererComponent{
        .color   = {0.1f, 0.2f, 0.3f, 1.0f},
        .visible = true
    }));

    engine::BehaviorGraph& sg        = scene.behaviorGraph();
    const uint32_t         tPlay     = sg.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::OnPlay});
    const uint32_t         tTick     = sg.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::OnTick});
    const uint32_t         tKeyHeld  = sg.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::OnKeyHeld, .key = aru::windowing::KeyCode::W});
    const uint32_t         tKeyPress = sg.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::OnKeyPressed, .key = aru::windowing::KeyCode::Space});

    const uint32_t aColor  = sg.addNode(engine::BehaviorNode{
        .kind            = engine::BehaviorNodeKind::SetColor,
        .targetEntityUid = 100u,
        .colorParam      = {0.9f, 0.4f, 0.2f, 1.0f}
    });
    const uint32_t aRot    = sg.addNode(engine::BehaviorNode{
        .kind            = engine::BehaviorNodeKind::RotateEntity,
        .targetEntityUid = 100u,
        .vecParam        = {0.0f, 1.0f, 0.0f},
        .scalarA         = 2.0f
    });
    const uint32_t aMove   = sg.addNode(engine::BehaviorNode{
        .kind            = engine::BehaviorNodeKind::MoveEntity,
        .targetEntityUid = 100u,
        .vecParam        = {1.0f, 0.0f, 0.0f},
        .scalarA         = 4.0f
    });
    const uint32_t aToggle = sg.addNode(engine::BehaviorNode{
        .kind            = engine::BehaviorNodeKind::ToggleVisible,
        .targetEntityUid = 100u
    });
    const uint32_t aOrbit  = sg.addNode(engine::BehaviorNode{
        .kind            = engine::BehaviorNodeKind::OrbitAround,
        .targetEntityUid = 100u,
        .vecParam        = {2.0f, 3.0f, -1.0f},
        .scalarA         = 5.0f,
        .scalarB         = 1.0f
    });
    const uint32_t aPulse  = sg.addNode(engine::BehaviorNode{
        .kind            = engine::BehaviorNodeKind::PulseScale,
        .targetEntityUid = 100u,
        .scalarA         = 1.0f,
        .scalarB         = 0.5f
    });

    ARU_EXPECT(sg.connect(tPlay, aColor));
    ARU_EXPECT(sg.connect(tTick, aRot));
    ARU_EXPECT(sg.connect(tKeyHeld, aMove));
    ARU_EXPECT(sg.connect(tKeyPress, aToggle));

    constexpr float            dt  = 0.5f;
    engine::BehaviorInputState inp{};

    // Step 1: justEnteredPlay = false -> OnPlay does NOT fire, only OnTick -> RotateEntity fires.
    ARU_EXPECT_EQ(engine::evaluateBehaviorStep(scene, inp, dt, 0.0f, false), uint32_t{1u});
    ARU_EXPECT(vec4ApproxEq(scene.meshRenderers().get(ent)->color, {0.1f, 0.2f, 0.3f, 1.0f}));
    ARU_EXPECT(vec3ApproxEq(scene.transforms().get(ent)->rotationEuler, {0.0f, 1.0f, 0.0f}));
    ARU_EXPECT(vec3ApproxEq(scene.transforms().get(ent)->position, {0.0f, 0.0f, 0.0f}));
    ARU_EXPECT(scene.meshRenderers().get(ent)->visible);

    // Step 2: justEnteredPlay = true + W held + Space pressed -> OnPlay, OnTick, OnKeyHeld, OnKeyPressed all fire (4 actions).
    inp.setKeyDown(aru::windowing::KeyCode::W, true);
    inp.setKeyPressed(aru::windowing::KeyCode::Space, true);
    ARU_EXPECT_EQ(engine::evaluateBehaviorStep(scene, inp, dt, 0.0f, true), uint32_t{4u});
    ARU_EXPECT(vec4ApproxEq(scene.meshRenderers().get(ent)->color, {0.9f, 0.4f, 0.2f, 1.0f}));
    ARU_EXPECT(vec4ApproxEq(scene.spriteRenderers().get(ent)->color, {0.9f, 0.4f, 0.2f, 1.0f}));
    ARU_EXPECT(vec3ApproxEq(scene.transforms().get(ent)->rotationEuler, {0.0f, 2.0f, 0.0f}));
    ARU_EXPECT(vec3ApproxEq(scene.transforms().get(ent)->position, {2.0f, 0.0f, 0.0f}));
    ARU_EXPECT(!scene.meshRenderers().get(ent)->visible);
    ARU_EXPECT(!scene.spriteRenderers().get(ent)->visible);

    // OrbitAround & PulseScale exact evaluation.
    engine::Scene          orbitScene{};
    const engine::EntityId orbEnt = orbitScene.createEntityWithUid(200u, "Orb");
    const uint32_t         ot     = orbitScene.behaviorGraph().addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::OnTick});
    const uint32_t         oo     = orbitScene.behaviorGraph().addNode(engine::BehaviorNode{
        .kind            = engine::BehaviorNodeKind::OrbitAround,
        .targetEntityUid = 200u,
        .vecParam        = {2.0f, 3.0f, -1.0f},
        .scalarA         = 5.0f,
        .scalarB         = 1.0f
    });
    const uint32_t         op     = orbitScene.behaviorGraph().addNode(engine::BehaviorNode{
        .kind            = engine::BehaviorNodeKind::PulseScale,
        .targetEntityUid = 200u,
        .scalarA         = 1.0f,
        .scalarB         = 0.5f
    });
    ARU_EXPECT(orbitScene.behaviorGraph().connect(ot, oo));
    ARU_EXPECT(orbitScene.behaviorGraph().connect(ot, op));
    static_cast<void>(aOrbit);
    static_cast<void>(aPulse);
    const float elapsed = 0.25f;
    ARU_EXPECT_EQ(engine::evaluateBehaviorStep(orbitScene, engine::BehaviorInputState{}, dt, elapsed, false), uint32_t{2u});
    const math::Vec3 expectedOrbPos{
        2.0f + std::cos(elapsed * 1.0f) * 5.0f,
        3.0f + 0.35f * std::sin(elapsed * 1.6f),
        -1.0f + std::sin(elapsed * 1.0f) * 5.0f
    };
    const float expectedScale = 1.0f + 0.5f * std::sin(elapsed * 4.0f);
    ARU_EXPECT(vec3ApproxEq(orbitScene.transforms().get(orbEnt)->position, expectedOrbPos));
    ARU_EXPECT(vec3ApproxEq(orbitScene.transforms().get(orbEnt)->scale, {expectedScale, expectedScale, expectedScale}));

    // Disabled intermediate node cuts off traversal.
    engine::Scene          cutScene{};
    const engine::EntityId cutEnt = cutScene.createEntityWithUid(300u, "Cut");
    ARU_EXPECT(cutScene.addMeshRenderer(cutEnt, engine::MeshRendererComponent{.visible = true}));
    auto&          cg   = cutScene.behaviorGraph();
    const uint32_t cTr  = cg.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::OnTick});
    const uint32_t cMid = cg.addNode(engine::BehaviorNode{
        .kind            = engine::BehaviorNodeKind::RotateEntity,
        .targetEntityUid = 300u,
        .vecParam        = {0.0f, 1.0f, 0.0f},
        .scalarA         = 1.0f,
        .enabled         = false
    });
    const uint32_t cEnd = cg.addNode(engine::BehaviorNode{
        .kind            = engine::BehaviorNodeKind::ToggleVisible,
        .targetEntityUid = 300u
    });
    ARU_EXPECT(cg.connect(cTr, cMid));
    ARU_EXPECT(cg.connect(cMid, cEnd));
    ARU_EXPECT_EQ(engine::evaluateBehaviorStep(cutScene, engine::BehaviorInputState{}, dt, 0.0f, false), uint32_t{0u});
    ARU_EXPECT(cutScene.meshRenderers().get(cutEnt)->visible);

    // Diamond DAG executes shared sink action at most once per trigger firing.
    engine::Scene          diaScene{};
    const engine::EntityId diaEnt = diaScene.createEntityWithUid(400u, "Dia");
    ARU_EXPECT(diaScene.addMeshRenderer(diaEnt, engine::MeshRendererComponent{.visible = true}));
    auto&          dg      = diaScene.behaviorGraph();
    const uint32_t dRoot   = dg.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::OnTick});
    const uint32_t dLeft   = dg.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::RotateEntity, .targetEntityUid = 400u, .vecParam = {1.0f, 0.0f, 0.0f}, .scalarA = 1.0f});
    const uint32_t dRight  = dg.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::RotateEntity, .targetEntityUid = 400u, .vecParam = {0.0f, 0.0f, 1.0f}, .scalarA = 1.0f});
    const uint32_t dShared = dg.addNode(engine::BehaviorNode{.kind = engine::BehaviorNodeKind::ToggleVisible, .targetEntityUid = 400u});
    ARU_EXPECT(dg.connect(dRoot, dLeft));
    ARU_EXPECT(dg.connect(dRoot, dRight));
    ARU_EXPECT(dg.connect(dLeft, dShared));
    ARU_EXPECT(dg.connect(dRight, dShared));
    ARU_EXPECT_EQ(engine::evaluateBehaviorStep(diaScene, engine::BehaviorInputState{}, 1.0f, 0.0f, false), uint32_t{3u});
    // Toggled exactly once: true -> false (not twice back to true).
    ARU_EXPECT(!diaScene.meshRenderers().get(diaEnt)->visible);

    // BehaviorInputState::clear() resets both arrays.
    inp.clear();
    ARU_EXPECT(!inp.isKeyDown(aru::windowing::KeyCode::W));
    ARU_EXPECT(!inp.isKeyPressed(aru::windowing::KeyCode::Space));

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

    // Customize one seeded node to exercise non-default colorParam/enabled/scalarB/editorPosition.
    if (engine::BehaviorNode* firstNode = srcScene.behaviorGraph().findNode(1u)) {
        firstNode->colorParam     = {0.25f, 0.50f, 0.75f, 0.90f};
        firstNode->scalarB        = 1.625f;
        firstNode->editorPosition = {33.5f, 44.25f};
        firstNode->enabled        = false;
    }

    const std::string text = engine::serializeSceneToArucsn(srcScene, "BehaviorRT");
    ARU_EXPECT(text.find("[behavior_node ") != std::string::npos);
    ARU_EXPECT(text.find("[behavior_edge]") != std::string::npos);

    engine::Scene dstScene{};
    std::string   dstName{};
    const auto    rtRes = engine::deserializeSceneFromArucsn(text, dstScene, &dstName);
    ARU_EXPECT(rtRes.has_value());
    if (rtRes.has_value()) {
        ARU_EXPECT_EQ(dstName, std::string{"BehaviorRT"});
        ARU_EXPECT_EQ(dstScene.entityCount(), srcScene.entityCount());
        ARU_EXPECT_EQ(dstScene.behaviorGraph().nodeCount(), static_cast<size_t>(7u));
        ARU_EXPECT_EQ(dstScene.behaviorGraph().edgeCount(), static_cast<size_t>(4u));

        for (const engine::BehaviorNode& srcNode : srcScene.behaviorGraph().nodes()) {
            const engine::BehaviorNode* dstNode = dstScene.behaviorGraph().findNode(srcNode.id);
            ARU_EXPECT(dstNode != nullptr);
            if (dstNode == nullptr) {
                continue;
            }
            ARU_EXPECT_EQ(dstNode->kind, srcNode.kind);
            ARU_EXPECT_EQ(dstNode->targetEntityUid, srcNode.targetEntityUid);
            ARU_EXPECT_EQ(dstNode->key, srcNode.key);
            ARU_EXPECT(vec3ApproxEq(dstNode->vecParam, srcNode.vecParam));
            ARU_EXPECT(vec4ApproxEq(dstNode->colorParam, srcNode.colorParam));
            ARU_EXPECT(approxEq(dstNode->scalarA, srcNode.scalarA));
            ARU_EXPECT(approxEq(dstNode->scalarB, srcNode.scalarB));
            ARU_EXPECT(vec2ApproxEq(dstNode->editorPosition, srcNode.editorPosition));
            ARU_EXPECT_EQ(dstNode->enabled, srcNode.enabled);
        }

        const auto srcEdges = srcScene.behaviorGraph().edges();
        const auto dstEdges = dstScene.behaviorGraph().edges();
        ARU_EXPECT_EQ(dstEdges.size(), srcEdges.size());
        for (size_t i = 0u; i < srcEdges.size() && i < dstEdges.size(); ++i) {
            ARU_EXPECT(dstEdges[i] == srcEdges[i]);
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
    const engine::BehaviorNode* sciNode = sciScene.behaviorGraph().findNode(1u);
    ARU_EXPECT(sciNode != nullptr);
    if (sciNode != nullptr) {
        ARU_EXPECT(approxEq(sciNode->scalarA, 0.015f));
        ARU_EXPECT(approxEq(sciNode->scalarB, -22.5f));
        ARU_EXPECT(vec2ApproxEq(sciNode->editorPosition, {10.5f, 20.25f}));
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
    const uint32_t actToggle = graph.addNode(engine::BehaviorNode{
        .kind            = engine::BehaviorNodeKind::ToggleVisible,
        .targetEntityUid = 500u
    });
    ARU_EXPECT(graph.connect(trigSpace, actToggle));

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

int main() {
    return aru::test::runAllTests();
}
