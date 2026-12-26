#include "test_harness.hpp"

#include <cstdint>
#include <limits>
#include <string>
#include <vector>

import aru;

namespace {
    using namespace aru::base;

    namespace handle {
        class PinnedItem;
    }

    class PinnedItem {
        int value{};
        int* destroyedCounter{};

        PinnedItem(int initialValue, int* counter) noexcept
            : value{initialValue}, destroyedCounter{counter} {}

        friend class handle::PinnedItem;

        public:
        ~PinnedItem() noexcept {
            if (destroyedCounter != nullptr) {
                ++(*destroyedCounter);
            }
        }

        PinnedItem(const PinnedItem&)            = delete;
        PinnedItem& operator=(const PinnedItem&) = delete;

        PinnedItem(PinnedItem&&) noexcept            = delete;
        PinnedItem& operator=(PinnedItem&&) noexcept = delete;

        [[nodiscard]] static Owner<PinnedItem> create(int initialValue, int* counter) {
            return adoptOwner(new PinnedItem(initialValue, counter));
        }
    };

    namespace handle {
        class PinnedItem {
            ::PinnedItem& baseItem;

            public:
            explicit PinnedItem(::PinnedItem& target) noexcept : baseItem{target} {}

            [[nodiscard]] const ::PinnedItem* address() const noexcept { return &baseItem; }
            [[nodiscard]] int                 value() const noexcept { return baseItem.value; }
            void                              setValue(int next) noexcept { baseItem.value = next; }
        };
    }

    struct PlainStruct {
        int value{};
    };

    enum class SampleFlag : uint32_t {
        None  = 0x00000000,
        Read  = 0x00000001,
        Write = 0x00000002,
        Exec  = 0x00000004
    };

    struct ItemTag {};

    struct TrackedItem {
        int               id{};
        std::vector<int>* destroyOrder{};

        TrackedItem(int itemId, std::vector<int>* order) noexcept
            : id{itemId}, destroyOrder{order} {}

        ~TrackedItem() noexcept {
            if (destroyOrder != nullptr) {
                destroyOrder->push_back(id);
            }
        }

        TrackedItem(const TrackedItem&)            = delete;
        TrackedItem& operator=(const TrackedItem&) = delete;

        TrackedItem(TrackedItem&& other) noexcept
            : id{other.id}, destroyOrder{other.destroyOrder} {
            other.destroyOrder = nullptr;
        }

        TrackedItem& operator=(TrackedItem&& other) noexcept {
            if (this != &other) {
                if (destroyOrder != nullptr) {
                    destroyOrder->push_back(id);
                }
                id                 = other.id;
                destroyOrder       = other.destroyOrder;
                other.destroyOrder = nullptr;
            }
            return *this;
        }
    };
}

static_assert(PinnedDataClass<PinnedItem>);
static_assert(!PinnedDataClass<PlainStruct>);
static_assert(sizeof(Flags<SampleFlag>) == sizeof(uint32_t));
static_assert(currentPlatform() == Platform::Windows || currentPlatform() == Platform::Linux || currentPlatform() == Platform::Unknown);

ARU_TEST("base.Types constants and platform helpers") {
    ARU_EXPECT_EQ(invalidIndex, std::numeric_limits<uint32_t>::max());
    ARU_EXPECT_EQ(invalidGeneration, 0u);
    ARU_EXPECT_EQ(platformName(Platform::Windows), std::string_view{"Windows"});
    ARU_EXPECT_EQ(platformName(Platform::Linux), std::string_view{"Linux"});
    ARU_EXPECT_EQ(platformName(Platform::Unknown), std::string_view{"Unknown"});
#if defined(_WIN32)
    ARU_EXPECT_EQ(currentPlatform(), Platform::Windows);
#elif defined(__linux__)
    ARU_EXPECT_EQ(currentPlatform(), Platform::Linux);
#endif
}

ARU_TEST("base.Owner pinned address stability and deterministic destruction") {
    int destroyedCount = 0;
    {
        Owner<PinnedItem> owner = PinnedItem::create(10, &destroyedCount);
        const PinnedItem* rawAddress = owner.get();
        handle::PinnedItem item{*owner};

        ARU_EXPECT_EQ(item.address(), rawAddress);
        ARU_EXPECT_EQ(item.value(), 10);
        item.setValue(99);
        ARU_EXPECT_EQ(item.value(), 99);
        ARU_EXPECT_EQ(destroyedCount, 0);
    }
    ARU_EXPECT_EQ(destroyedCount, 1);
}

ARU_TEST("base.Error formatting and Result helpers") {
    ARU_EXPECT_EQ(errorCodeName(ErrorCode::None), std::string_view{"None"});
    ARU_EXPECT_EQ(errorCodeName(ErrorCode::InvalidHandle), std::string_view{"InvalidHandle"});
    ARU_EXPECT_EQ(errorCodeName(ErrorCode::GraphicsFailure), std::string_view{"GraphicsFailure"});

    const Error plain = Error::make(ErrorCode::NotFound, "Shader missing");
    ARU_EXPECT_EQ(plain.format(), std::string{"[NotFound] Shader missing"});
    ARU_EXPECT(!plain.nativeCode.has_value());

    const Error withNative = Error::make(ErrorCode::GraphicsFailure, "vkCreateInstance failed", -7);
    ARU_EXPECT_EQ(withNative.format(), std::string{"[GraphicsFailure] vkCreateInstance failed (native=-7)"});
    ARU_EXPECT_EQ(withNative.nativeCode.value(), static_cast<int64_t>(-7));

    const Result<int> ok{123};
    ARU_EXPECT(ok.has_value());
    ARU_EXPECT_EQ(ok.value(), 123);

    const Result<int> failed = makeUnexpected(ErrorCode::InvalidArgument, "Bad extent", 42);
    ARU_EXPECT(!failed.has_value());
    ARU_EXPECT_EQ(failed.error().code, ErrorCode::InvalidArgument);
    ARU_EXPECT_EQ(failed.error().nativeCode.value(), static_cast<int64_t>(42));
}

ARU_TEST("base.Flags raw helpers and wrapper operators") {
    const uint32_t rawBits = toFlagBits(SampleFlag::Read) | toFlagBits(SampleFlag::Write);
    ARU_EXPECT(hasFlag(rawBits, SampleFlag::Read));
    ARU_EXPECT(hasFlag(rawBits, SampleFlag::Write));
    ARU_EXPECT(!hasFlag(rawBits, SampleFlag::Exec));
    ARU_EXPECT(hasAllFlags(rawBits, toFlagBits(SampleFlag::Read) | toFlagBits(SampleFlag::Write)));
    ARU_EXPECT(!hasAllFlags(rawBits, rawBits | toFlagBits(SampleFlag::Exec)));
    ARU_EXPECT(hasAnyFlag(rawBits, toFlagBits(SampleFlag::Exec) | toFlagBits(SampleFlag::Read)));
    ARU_EXPECT(!hasAnyFlag(rawBits, toFlagBits(SampleFlag::Exec)));

    Flags<SampleFlag> flags{};
    ARU_EXPECT(flags.empty());
    ARU_EXPECT(!static_cast<bool>(flags));

    flags = SampleFlag::Read | Flags<SampleFlag>{SampleFlag::Exec};
    ARU_EXPECT(static_cast<bool>(flags));
    ARU_EXPECT(flags.has(SampleFlag::Read));
    ARU_EXPECT(flags.has(SampleFlag::Exec));
    ARU_EXPECT(!flags.has(SampleFlag::Write));
    ARU_EXPECT(flags.hasAny(SampleFlag::Write | Flags<SampleFlag>{SampleFlag::Exec}));
    ARU_EXPECT(flags.hasAll(SampleFlag::Read | Flags<SampleFlag>{SampleFlag::Exec}));

    flags.set(SampleFlag::Write);
    ARU_EXPECT(flags.has(SampleFlag::Write));
    flags.clear(SampleFlag::Read);
    ARU_EXPECT(!flags.has(SampleFlag::Read));

    flags ^= SampleFlag::Write;
    ARU_EXPECT(!flags.has(SampleFlag::Write));
    flags |= SampleFlag::Read;
    flags &= Flags<SampleFlag>{SampleFlag::Read};
    ARU_EXPECT_EQ(flags.bits(), toFlagBits(SampleFlag::Read));

    const Flags<SampleFlag> inverted = ~flags;
    ARU_EXPECT(!inverted.has(SampleFlag::Read));
    ARU_EXPECT(inverted.has(SampleFlag::Write));
    ARU_EXPECT(inverted.has(SampleFlag::Exec));
}

ARU_TEST("base.Log level control and emission") {
    ARU_EXPECT_EQ(logLevelName(LogLevel::Trace), std::string_view{"TRACE"});
    ARU_EXPECT_EQ(logLevelName(LogLevel::Debug), std::string_view{"DEBUG"});
    ARU_EXPECT_EQ(logLevelName(LogLevel::Info), std::string_view{"INFO"});
    ARU_EXPECT_EQ(logLevelName(LogLevel::Warn), std::string_view{"WARN"});
    ARU_EXPECT_EQ(logLevelName(LogLevel::Error), std::string_view{"ERROR"});
    ARU_EXPECT_EQ(logLevelName(LogLevel::Off), std::string_view{"OFF"});

    const LogLevel previous = getLogLevel();
    setLogLevel(LogLevel::Off);
    ARU_EXPECT_EQ(getLogLevel(), LogLevel::Off);
    logWarn("Test", "This message should be suppressed");

    setLogLevel(LogLevel::Info);
    ARU_EXPECT_EQ(getLogLevel(), LogLevel::Info);
    logInfo("Test", "Log smoke check value={}", 7);

    setLogLevel(previous);
    ARU_EXPECT_EQ(getLogLevel(), previous);
}

ARU_TEST("base.Pool invalid handles, emplace, lookup, and ABA reuse") {
    ResourcePool<int, ItemTag> pool{};
    ARU_EXPECT(pool.empty());
    ARU_EXPECT_EQ(pool.size(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(pool.capacity(), static_cast<size_t>(0u));

    const GenerationalHandle<ItemTag> defaultHandle{};
    ARU_EXPECT(!defaultHandle.isValid());
    ARU_EXPECT(!pool.isAlive(defaultHandle));
    ARU_EXPECT_EQ(pool.get(defaultHandle), static_cast<int*>(nullptr));
    const auto invalidLookup = pool.getChecked(defaultHandle);
    ARU_EXPECT(!invalidLookup.has_value());
    ARU_EXPECT_EQ(invalidLookup.error().code, ErrorCode::InvalidHandle);
    ARU_EXPECT(!pool.destroy(defaultHandle));

    const GenerationalHandle<ItemTag> oobHandle{.index = 999u, .generation = 1u};
    ARU_EXPECT(oobHandle.isValid());
    ARU_EXPECT(!pool.isAlive(oobHandle));
    ARU_EXPECT_EQ(pool.get(oobHandle), static_cast<int*>(nullptr));
    ARU_EXPECT(!pool.destroy(oobHandle));

    const auto h1 = pool.emplace(100);
    const auto h2 = pool.emplace(200);
    ARU_EXPECT(h1.isValid());
    ARU_EXPECT(h2.isValid());
    ARU_EXPECT_EQ(pool.size(), static_cast<size_t>(2u));
    ARU_EXPECT_EQ(pool.capacity(), static_cast<size_t>(2u));
    ARU_EXPECT(pool.isAlive(h1));
    ARU_EXPECT(pool.isAlive(h2));
    ARU_EXPECT_EQ(*pool.get(h1), 100);
    ARU_EXPECT_EQ(pool.getChecked(h2).value().get(), 200);

    const bool firstDestroy = pool.destroy(h1);
    ARU_EXPECT(firstDestroy);
    ARU_EXPECT(!pool.isAlive(h1));
    ARU_EXPECT_EQ(pool.get(h1), static_cast<int*>(nullptr));
    ARU_EXPECT_EQ(pool.size(), static_cast<size_t>(1u));

    // Double destroy must return false without affecting pool size or free list.
    const bool secondDestroy = pool.destroy(h1);
    ARU_EXPECT(!secondDestroy);
    ARU_EXPECT_EQ(pool.size(), static_cast<size_t>(1u));

    // Slot reuse must bump generation and reject the old handle (ABA protection).
    const auto h3 = pool.emplace(300);
    ARU_EXPECT_EQ(h3.index, h1.index);
    ARU_EXPECT(h3.generation > h1.generation);
    ARU_EXPECT(h3 != h1);
    ARU_EXPECT(!pool.isAlive(h1));
    ARU_EXPECT_EQ(pool.get(h1), static_cast<int*>(nullptr));
    ARU_EXPECT(pool.isAlive(h3));
    ARU_EXPECT_EQ(*pool.get(h3), 300);
    ARU_EXPECT_EQ(pool.size(), static_cast<size_t>(2u));

    // forEachAlive must visit only living items.
    int sum = 0;
    const auto& constPool = pool;
    constPool.forEachAlive([&sum](GenerationalHandle<ItemTag> handle, const int& val) {
        if (handle.isValid()) {
            sum += val;
        }
    });
    ARU_EXPECT_EQ(sum, 500);
}

ARU_TEST("base.Pool clear destroys in reverse order and preserves ABA protection") {
    std::vector<int> destroyOrder{};
    ResourcePool<TrackedItem, ItemTag> pool{};

    const auto h0 = pool.emplace(0, &destroyOrder);
    const auto h1 = pool.emplace(1, &destroyOrder);
    const auto h2 = pool.emplace(2, &destroyOrder);
    ARU_EXPECT_EQ(pool.size(), static_cast<size_t>(3u));

    pool.clear();
    ARU_EXPECT(pool.empty());
    ARU_EXPECT_EQ(pool.size(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(destroyOrder.size(), static_cast<size_t>(3u));
    ARU_EXPECT_EQ(destroyOrder[0], 2);
    ARU_EXPECT_EQ(destroyOrder[1], 1);
    ARU_EXPECT_EQ(destroyOrder[2], 0);

    // Re-emplacing after clear must yield bumped generations so old handles remain invalid.
    const auto n0 = pool.emplace(10, &destroyOrder);
    ARU_EXPECT_EQ(n0.index, h0.index);
    ARU_EXPECT(n0.generation > h0.generation);
    ARU_EXPECT(!pool.isAlive(h0));
    ARU_EXPECT(!pool.isAlive(h1));
    ARU_EXPECT(!pool.isAlive(h2));
    ARU_EXPECT(pool.isAlive(n0));

    destroyOrder.clear();
}

ARU_TEST("base.Pool move semantics transfer ownership cleanly") {
    ResourcePool<int, ItemTag> source{};
    const auto h1 = source.emplace(77);

    ResourcePool<int, ItemTag> moved{std::move(source)};
    ARU_EXPECT(source.empty());
    ARU_EXPECT_EQ(source.size(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(moved.size(), static_cast<size_t>(1u));
    ARU_EXPECT(moved.isAlive(h1));
    ARU_EXPECT_EQ(*moved.get(h1), 77);
}

int main() {
    return aru::test::runAllTests();
}
