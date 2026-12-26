#include <cstdint>
#include <string>

import aru;

namespace demo {
    namespace handle {
        class Session;
    }

    class Session {
        std::string name{};
        uint32_t    frameCount{0u};

        explicit Session(std::string sessionName) noexcept : name{std::move(sessionName)} {}

        friend class handle::Session;

        public:
        ~Session() noexcept = default;

        Session(const Session&)            = delete;
        Session& operator=(const Session&) = delete;

        Session(Session&&) noexcept            = delete;
        Session& operator=(Session&&) noexcept = delete;

        [[nodiscard]] static aru::base::Owner<Session> create(std::string sessionName) {
            return aru::base::adoptOwner(new Session(std::move(sessionName)));
        }
    };

    namespace handle {
        class Session {
            demo::Session& baseSession;

            public:
            explicit Session(demo::Session& target) noexcept : baseSession{target} {}

            void advanceFrame() noexcept { ++baseSession.frameCount; }

            [[nodiscard]] const std::string& name() const noexcept { return baseSession.name; }
            [[nodiscard]] uint32_t           frameCount() const noexcept { return baseSession.frameCount; }
        };
    }

    enum class DemoFlag : uint32_t {
        None     = 0x00000000,
        Graphics = 0x00000001,
        Compute  = 0x00000002,
        Transfer = 0x00000004
    };

    struct ResourceTag {};
    struct ResourceData {
        std::string label{};
    };
}

int main() {
    using namespace aru::base;

#if defined(ARU_DEBUG) && ARU_DEBUG
    constexpr const char* buildMode = "Debug";
#else
    constexpr const char* buildMode = "Release";
#endif

    logInfo("Sandbox", "Arunimesta Engine Phase 1 started (platform={}, mode={})", platformName(currentPlatform()), buildMode);

    static_assert(PinnedDataClass<demo::Session>);
    Owner<demo::Session> sessionOwner = demo::Session::create("Phase1-Smoke");
    demo::handle::Session session(*sessionOwner);
    session.advanceFrame();
    logInfo("Sandbox", "Session='{}', frame={}", session.name(), session.frameCount());

    const Flags<demo::DemoFlag> flags = demo::DemoFlag::Graphics | Flags<demo::DemoFlag>{demo::DemoFlag::Transfer};
    logInfo("Sandbox", "Flags mask=0x{:08X}, hasGraphics={}, hasCompute={}", flags.bits(), flags.has(demo::DemoFlag::Graphics), flags.has(demo::DemoFlag::Compute));

    const Result<uint32_t> okResult{42u};
    const Result<uint32_t> errResult = makeUnexpected(ErrorCode::NotSupported, "Vulkan layer starts in Phase 3");
    logInfo("Sandbox", "Result ok={}, err={}", okResult.value(), errResult.error().format());

    ResourcePool<demo::ResourceData, demo::ResourceTag> pool{};
    const auto h1 = pool.emplace(demo::ResourceData{.label = "QuadVertexBuffer"});
    const auto h2 = pool.emplace(demo::ResourceData{.label = "DefaultSampler"});
    logInfo("Sandbox", "Pool size={}, capacity={}, h1=({},{}), h2=({},{})", pool.size(), pool.capacity(), h1.index, h1.generation, h2.index, h2.generation);

    const bool destroyed = pool.destroy(h1);
    logInfo("Sandbox", "Destroyed h1={}, h1Alive={}, poolSize={}", destroyed, pool.isAlive(h1), pool.size());

    pool.clear();
    logInfo("Sandbox", "Sandbox completed cleanly (poolSize={})", pool.size());
    return 0;
}
