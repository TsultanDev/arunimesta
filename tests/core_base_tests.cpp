#include "test_harness.hpp"

#include <cstdint>
#include <limits>
#include <string>
#include <type_traits>
#include <vector>

import aru;

namespace {
    using namespace aru::base;

    class PinnedItem {
        int  value_data{};
        int* destroyed_counter{};

        PinnedItem(int initial_value, int* counter) noexcept
            : value_data{initial_value}, destroyed_counter{counter} {}

        public:
        ~PinnedItem() noexcept {
            if (destroyed_counter != nullptr) {
                ++(*destroyed_counter);
            }
        }

        PinnedItem(const PinnedItem&)            = delete("Pinned object; manage via Handle<T>");
        PinnedItem& operator=(const PinnedItem&) = delete("Pinned object; manage via Handle<T>");

        PinnedItem(PinnedItem&&) noexcept            = delete("Pinned object; manage via Handle<T>");
        PinnedItem& operator=(PinnedItem&&) noexcept = delete("Pinned object; manage via Handle<T>");

        [[nodiscard]] static Handle<PinnedItem> create(int initial_value, int* counter) {
            return adoptHandle(new PinnedItem(initial_value, counter));
        }

        [[nodiscard]] const PinnedItem* address() const noexcept { return this; }
        [[nodiscard]] int               value() const noexcept { return value_data; }
        void                            setValue(int next) noexcept { value_data = next; }
    };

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
        std::vector<int>* destroy_order{};

        TrackedItem(int item_id, std::vector<int>* order) noexcept
            : id{item_id}, destroy_order{order} {}

        ~TrackedItem() noexcept {
            if (destroy_order != nullptr) {
                destroy_order->push_back(id);
            }
        }

        TrackedItem(const TrackedItem&)            = delete("TrackedItem is move-only");
        TrackedItem& operator=(const TrackedItem&) = delete("TrackedItem is move-only");

        TrackedItem(TrackedItem&& other) noexcept
            : id{other.id}, destroy_order{other.destroy_order} {
            other.destroy_order = nullptr;
        }

        TrackedItem& operator=(TrackedItem&& other) noexcept {
            if (this != &other) {
                if (destroy_order != nullptr) {
                    destroy_order->push_back(id);
                }
                id                  = other.id;
                destroy_order       = other.destroy_order;
                other.destroy_order = nullptr;
            }
            return *this;
        }
    };
}

static_assert(PinnedObject<PinnedItem>);
static_assert(!PinnedObject<PlainStruct>);
static_assert(!std::is_polymorphic_v<PinnedItem>);
static_assert(sizeof(Flags<SampleFlag>) == sizeof(uint32_t));
static_assert(currentPlatform() == Platform::Windows || currentPlatform() == Platform::Linux || currentPlatform() == Platform::Unknown);

ARU_TEST("base.Types constants and platform helpers") {
    ARU_EXPECT_EQ(invalid_index, std::numeric_limits<uint32_t>::max());
    ARU_EXPECT_EQ(invalid_generation, 0u);
    ARU_EXPECT_EQ(platformName(Platform::Windows), std::string_view{"Windows"});
    ARU_EXPECT_EQ(platformName(Platform::Linux), std::string_view{"Linux"});
    ARU_EXPECT_EQ(platformName(Platform::Unknown), std::string_view{"Unknown"});
#if defined(_WIN32)
    ARU_EXPECT_EQ(currentPlatform(), Platform::Windows);
#elif defined(__linux__)
    ARU_EXPECT_EQ(currentPlatform(), Platform::Linux);
#endif
}

ARU_TEST("base.Handle pinned address stability and deterministic destruction") {
    auto destroyed_count = int{0};
    {
        auto        item        = PinnedItem::create(10, &destroyed_count);
        const auto* raw_address = item.get();

        ARU_EXPECT_EQ(item->address(), raw_address);
        ARU_EXPECT_EQ(item->value(), 10);
        item->setValue(99);
        ARU_EXPECT_EQ(item->value(), 99);
        ARU_EXPECT_EQ(destroyed_count, 0);
    }
    ARU_EXPECT_EQ(destroyed_count, 1);
}

ARU_TEST("base.Error formatting and Result helpers") {
    ARU_EXPECT_EQ(errorCodeName(ErrorCode::None), std::string_view{"None"});
    ARU_EXPECT_EQ(errorCodeName(ErrorCode::InvalidHandle), std::string_view{"InvalidHandle"});
    ARU_EXPECT_EQ(errorCodeName(ErrorCode::GraphicsFailure), std::string_view{"GraphicsFailure"});

    const auto plain = Error::make(ErrorCode::NotFound, "Shader missing");
    ARU_EXPECT_EQ(plain.format(), std::string{"[NotFound] Shader missing"});
    ARU_EXPECT(!plain.native_code.has_value());

    const auto with_native = Error::make(ErrorCode::GraphicsFailure, "vkCreateInstance failed", -7);
    ARU_EXPECT_EQ(with_native.format(), std::string{"[GraphicsFailure] vkCreateInstance failed (native=-7)"});
    ARU_EXPECT_EQ(with_native.native_code.value(), static_cast<int64_t>(-7));

    const auto ok = Result<int>{123};
    ARU_EXPECT(ok.has_value());
    ARU_EXPECT_EQ(ok.value(), 123);

    const auto failed = Result<int>{makeUnexpected(ErrorCode::InvalidArgument, "Bad extent", 42)};
    ARU_EXPECT(!failed.has_value());
    ARU_EXPECT_EQ(failed.error().code, ErrorCode::InvalidArgument);
    ARU_EXPECT_EQ(failed.error().native_code.value(), static_cast<int64_t>(42));
}

ARU_TEST("base.Flags raw helpers and wrapper operators") {
    const auto raw_bits = toFlagBits(SampleFlag::Read) | toFlagBits(SampleFlag::Write);
    ARU_EXPECT(hasFlag(raw_bits, SampleFlag::Read));
    ARU_EXPECT(hasFlag(raw_bits, SampleFlag::Write));
    ARU_EXPECT(!hasFlag(raw_bits, SampleFlag::Exec));
    ARU_EXPECT(hasAllFlags(raw_bits, toFlagBits(SampleFlag::Read) | toFlagBits(SampleFlag::Write)));
    ARU_EXPECT(!hasAllFlags(raw_bits, raw_bits | toFlagBits(SampleFlag::Exec)));
    ARU_EXPECT(hasAnyFlag(raw_bits, toFlagBits(SampleFlag::Exec) | toFlagBits(SampleFlag::Read)));
    ARU_EXPECT(!hasAnyFlag(raw_bits, toFlagBits(SampleFlag::Exec)));

    auto flags = Flags<SampleFlag>{};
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

    const auto inverted = ~flags;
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

    const auto previous = getLogLevel();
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
    auto pool = ResourcePool<int, ItemTag>{};
    ARU_EXPECT(pool.empty());
    ARU_EXPECT_EQ(pool.size(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(pool.capacity(), static_cast<size_t>(0u));

    const auto default_handle = GenerationalHandle<ItemTag>{};
    ARU_EXPECT(!default_handle.isValid());
    ARU_EXPECT(!pool.isAlive(default_handle));
    ARU_EXPECT_EQ(pool.get(default_handle), static_cast<int*>(nullptr));
    const auto invalid_lookup = pool.getChecked(default_handle);
    ARU_EXPECT(!invalid_lookup.has_value());
    ARU_EXPECT_EQ(invalid_lookup.error().code, ErrorCode::InvalidHandle);
    ARU_EXPECT(!pool.destroy(default_handle));

    const auto oob_handle = GenerationalHandle<ItemTag>{.index = 999u, .generation = 1u};
    ARU_EXPECT(oob_handle.isValid());
    ARU_EXPECT(!pool.isAlive(oob_handle));
    ARU_EXPECT_EQ(pool.get(oob_handle), static_cast<int*>(nullptr));
    ARU_EXPECT(!pool.destroy(oob_handle));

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

    const auto first_destroy = pool.destroy(h1);
    ARU_EXPECT(first_destroy);
    ARU_EXPECT(!pool.isAlive(h1));
    ARU_EXPECT_EQ(pool.get(h1), static_cast<int*>(nullptr));
    ARU_EXPECT_EQ(pool.size(), static_cast<size_t>(1u));

    // Double destroy must return false without affecting pool size or free list.
    const auto second_destroy = pool.destroy(h1);
    ARU_EXPECT(!second_destroy);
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
    auto        sum        = int{0};
    const auto& const_pool = pool;
    const_pool.forEachAlive([&sum](GenerationalHandle<ItemTag> handle, const int& val) {
        if (handle.isValid()) {
            sum += val;
        }
    });
    ARU_EXPECT_EQ(sum, 500);
}

ARU_TEST("base.Pool clear destroys in reverse order and preserves ABA protection") {
    auto destroy_order = std::vector<int>{};
    auto pool          = ResourcePool<TrackedItem, ItemTag>{};

    const auto h0 = pool.emplace(0, &destroy_order);
    const auto h1 = pool.emplace(1, &destroy_order);
    const auto h2 = pool.emplace(2, &destroy_order);
    ARU_EXPECT_EQ(pool.size(), static_cast<size_t>(3u));

    pool.clear();
    ARU_EXPECT(pool.empty());
    ARU_EXPECT_EQ(pool.size(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(destroy_order.size(), static_cast<size_t>(3u));
    ARU_EXPECT_EQ(destroy_order[0], 2);
    ARU_EXPECT_EQ(destroy_order[1], 1);
    ARU_EXPECT_EQ(destroy_order[2], 0);

    // Re-emplacing after clear must yield bumped generations so old handles remain invalid.
    const auto n0 = pool.emplace(10, &destroy_order);
    ARU_EXPECT_EQ(n0.index, h0.index);
    ARU_EXPECT(n0.generation > h0.generation);
    ARU_EXPECT(!pool.isAlive(h0));
    ARU_EXPECT(!pool.isAlive(h1));
    ARU_EXPECT(!pool.isAlive(h2));
    ARU_EXPECT(pool.isAlive(n0));

    destroy_order.clear();
}

ARU_TEST("base.Pool move semantics transfer ownership cleanly") {
    auto       source = ResourcePool<int, ItemTag>{};
    const auto h1     = source.emplace(77);

    auto moved = ResourcePool<int, ItemTag>{std::move(source)};
    ARU_EXPECT(source.empty());
    ARU_EXPECT_EQ(source.size(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(moved.size(), static_cast<size_t>(1u));
    ARU_EXPECT(moved.isAlive(h1));
    ARU_EXPECT_EQ(*moved.get(h1), 77);
}

int main() {
    return aru::test::runAllTests();
}
