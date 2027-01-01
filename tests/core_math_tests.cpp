#include "test_harness.hpp"

#include <cmath>
#include <type_traits>

import aru;

namespace {
    using namespace aru::math;

    [[nodiscard]] bool approxVec2(const Vec2& a, const Vec2& b, float eps = epsilon) noexcept {
        return approxEqual(a.x, b.x, eps) && approxEqual(a.y, b.y, eps);
    }

    [[nodiscard]] bool approxVec3(const Vec3& a, const Vec3& b, float eps = epsilon) noexcept {
        return approxEqual(a.x, b.x, eps) && approxEqual(a.y, b.y, eps) && approxEqual(a.z, b.z, eps);
    }

    [[nodiscard]] bool approxVec4(const Vec4& a, const Vec4& b, float eps = epsilon) noexcept {
        return approxEqual(a.x, b.x, eps) && approxEqual(a.y, b.y, eps) &&
               approxEqual(a.z, b.z, eps) && approxEqual(a.w, b.w, eps);
    }

    [[nodiscard]] bool approxRect(const Rect& a, const Rect& b, float eps = epsilon) noexcept {
        return approxEqual(a.x, b.x, eps) && approxEqual(a.y, b.y, eps) &&
               approxEqual(a.width, b.width, eps) && approxEqual(a.height, b.height, eps);
    }

    [[nodiscard]] bool approxMat4(const Mat4& a, const Mat4& b, float eps = epsilon) noexcept {
        return approxVec4(a[0], b[0], eps) && approxVec4(a[1], b[1], eps) &&
               approxVec4(a[2], b[2], eps) && approxVec4(a[3], b[3], eps);
    }

    [[nodiscard]] bool approxQuatEquivalent(const Quat& a, const Quat& b, float eps = epsilon) noexcept {
        const auto same = approxEqual(a.x, b.x, eps) && approxEqual(a.y, b.y, eps) &&
                          approxEqual(a.z, b.z, eps) && approxEqual(a.w, b.w, eps);
        const auto neg  = approxEqual(a.x, -b.x, eps) && approxEqual(a.y, -b.y, eps) &&
                          approxEqual(a.z, -b.z, eps) && approxEqual(a.w, -b.w, eps);
        return same || neg;
    }

    [[nodiscard]] Vec3 transformPoint(const Mat4& m, const Vec3& p) noexcept {
        const auto clip = m * Vec4{p.x, p.y, p.z, 1.0f};
        return {clip.x / clip.w, clip.y / clip.w, clip.z / clip.w};
    }
}

static_assert(std::is_trivially_copyable_v<Vec2>);
static_assert(std::is_trivially_copyable_v<Vec3>);
static_assert(std::is_trivially_copyable_v<Vec4>);
static_assert(std::is_trivially_copyable_v<EdgeInsets>);
static_assert(std::is_trivially_copyable_v<Rect>);
static_assert(std::is_trivially_copyable_v<Mat3>);
static_assert(std::is_trivially_copyable_v<Mat4>);
static_assert(std::is_trivially_copyable_v<Quat>);

static_assert(!std::is_polymorphic_v<Vec2>);
static_assert(!std::is_polymorphic_v<Vec3>);
static_assert(!std::is_polymorphic_v<Vec4>);
static_assert(!std::is_polymorphic_v<EdgeInsets>);
static_assert(!std::is_polymorphic_v<Rect>);
static_assert(!std::is_polymorphic_v<Mat3>);
static_assert(!std::is_polymorphic_v<Mat4>);
static_assert(!std::is_polymorphic_v<Quat>);

static_assert(approxEqual(toRadians(180.0f), pi));
static_assert(approxEqual(toRadians(90.0f), half_pi));
static_assert(approxEqual(toDegrees(pi), 180.0f));
static_assert(approxEqual(toDegrees(two_pi), 360.0f));
static_assert(clamp(-5, 0, 10) == 0);
static_assert(clamp(5, 0, 10) == 5);
static_assert(clamp(25, 0, 10) == 10);
static_assert(approxEqual(clamp(1.5f, 0.0f, 1.0f), 1.0f));
static_assert(approxEqual(lerp(10.0f, 20.0f, 0.0f), 10.0f));
static_assert(approxEqual(lerp(10.0f, 20.0f, 0.25f), 12.5f));
static_assert(approxEqual(lerp(10.0f, 20.0f, 1.0f), 20.0f));
static_assert(approxEqual(1.0f, 1.0f + 0.5e-5f));
static_assert(!approxEqual(1.0f, 1.01f));

ARU_TEST("math.Types conversions, clamp, lerp, and approxEqual") {
    ARU_EXPECT(approxEqual(toRadians(0.0f), 0.0f));
    ARU_EXPECT(approxEqual(toRadians(90.0f), half_pi));
    ARU_EXPECT(approxEqual(toRadians(360.0f), two_pi));
    ARU_EXPECT(approxEqual(toDegrees(toRadians(137.5f)), 137.5f, 1.0e-4f));

    ARU_EXPECT_EQ(clamp(-3.0f, -1.0f, 2.0f), -1.0f);
    ARU_EXPECT_EQ(clamp(0.5f, -1.0f, 2.0f), 0.5f);
    ARU_EXPECT_EQ(clamp(7.0f, -1.0f, 2.0f), 2.0f);

    ARU_EXPECT(approxEqual(lerp(-4.0f, 6.0f, 0.5f), 1.0f));
    ARU_EXPECT(approxEqual(lerp(0.0f, 10.0f, 1.5f), 15.0f));

    ARU_EXPECT(approxEqual(3.0f, 3.0f + 1.0e-6f));
    ARU_EXPECT(!approxEqual(3.0f, 3.001f));
    ARU_EXPECT(approxEqual(3.0f, 3.001f, 0.002f));
}

ARU_TEST("math.Vec operators, dot, length, normalize, cross, and lerp") {
    auto       v2a = Vec2{1.0f, 2.0f};
    const auto v2b = Vec2{3.0f, -4.0f};
    ARU_EXPECT_EQ(v2a + v2b, (Vec2{4.0f, -2.0f}));
    ARU_EXPECT_EQ(v2a - v2b, (Vec2{-2.0f, 6.0f}));
    ARU_EXPECT_EQ(-v2a, (Vec2{-1.0f, -2.0f}));
    ARU_EXPECT_EQ(v2a * 2.5f, (Vec2{2.5f, 5.0f}));
    ARU_EXPECT_EQ(2.5f * v2a, (Vec2{2.5f, 5.0f}));
    ARU_EXPECT_EQ(v2a / 2.0f, (Vec2{0.5f, 1.0f}));
    v2a += Vec2{2.0f, 3.0f};
    ARU_EXPECT_EQ(v2a, (Vec2{3.0f, 5.0f}));
    v2a -= Vec2{1.0f, 2.0f};
    ARU_EXPECT_EQ(v2a, (Vec2{2.0f, 3.0f}));
    v2a *= 2.0f;
    ARU_EXPECT_EQ(v2a, (Vec2{4.0f, 6.0f}));
    v2a /= 2.0f;
    ARU_EXPECT_EQ(v2a, (Vec2{2.0f, 3.0f}));

    ARU_EXPECT(approxEqual(dot(Vec2{2.0f, 3.0f}, Vec2{4.0f, -1.0f}), 5.0f));
    ARU_EXPECT(approxEqual(lengthSquared(Vec2{3.0f, 4.0f}), 25.0f));
    ARU_EXPECT(approxEqual(length(Vec2{3.0f, 4.0f}), 5.0f));
    ARU_EXPECT(approxVec2(normalize(Vec2{3.0f, 4.0f}), Vec2{0.6f, 0.8f}));
    ARU_EXPECT_EQ(normalize(Vec2{0.0f, 0.0f}), (Vec2{0.0f, 0.0f}));
    ARU_EXPECT_EQ(normalize(Vec2{1.0e-7f, 0.0f}), (Vec2{0.0f, 0.0f}));
    ARU_EXPECT(approxVec2(lerp(Vec2{0.0f, 10.0f}, Vec2{20.0f, 30.0f}, 0.25f), Vec2{5.0f, 15.0f}));

    auto       v3a = Vec3{1.0f, 2.0f, 3.0f};
    const auto v3b = Vec3{4.0f, -5.0f, 6.0f};
    ARU_EXPECT_EQ(v3a + v3b, (Vec3{5.0f, -3.0f, 9.0f}));
    ARU_EXPECT_EQ(v3a - v3b, (Vec3{-3.0f, 7.0f, -3.0f}));
    ARU_EXPECT_EQ(-v3a, (Vec3{-1.0f, -2.0f, -3.0f}));
    ARU_EXPECT_EQ(v3a * 2.0f, (Vec3{2.0f, 4.0f, 6.0f}));
    ARU_EXPECT_EQ(2.0f * v3a, (Vec3{2.0f, 4.0f, 6.0f}));
    ARU_EXPECT_EQ(v3a / 2.0f, (Vec3{0.5f, 1.0f, 1.5f}));
    v3a += v3b;
    v3a -= v3b;
    v3a *= 3.0f;
    v3a /= 3.0f;
    ARU_EXPECT_EQ(v3a, (Vec3{1.0f, 2.0f, 3.0f}));

    ARU_EXPECT(approxEqual(dot(v3a, v3b), 12.0f));
    ARU_EXPECT(approxEqual(lengthSquared(Vec3{2.0f, 3.0f, 6.0f}), 49.0f));
    ARU_EXPECT(approxEqual(length(Vec3{2.0f, 3.0f, 6.0f}), 7.0f));
    ARU_EXPECT(approxVec3(normalize(Vec3{2.0f, 3.0f, 6.0f}), Vec3{2.0f / 7.0f, 3.0f / 7.0f, 6.0f / 7.0f}));
    ARU_EXPECT_EQ(normalize(Vec3{0.0f, 0.0f, 0.0f}), (Vec3{0.0f, 0.0f, 0.0f}));
    ARU_EXPECT_EQ(cross(Vec3{1.0f, 0.0f, 0.0f}, Vec3{0.0f, 1.0f, 0.0f}), (Vec3{0.0f, 0.0f, 1.0f}));
    ARU_EXPECT_EQ(cross(Vec3{0.0f, 1.0f, 0.0f}, Vec3{0.0f, 0.0f, 1.0f}), (Vec3{1.0f, 0.0f, 0.0f}));
    ARU_EXPECT_EQ(cross(Vec3{0.0f, 0.0f, 1.0f}, Vec3{1.0f, 0.0f, 0.0f}), (Vec3{0.0f, 1.0f, 0.0f}));
    ARU_EXPECT(approxVec3(lerp(Vec3{0.0f, 0.0f, 0.0f}, Vec3{10.0f, 20.0f, 30.0f}, 0.5f), Vec3{5.0f, 10.0f, 15.0f}));

    auto       v4a = Vec4{1.0f, 2.0f, 3.0f, 4.0f};
    const auto v4b = Vec4{-1.0f, 0.0f, 1.0f, 2.0f};
    ARU_EXPECT_EQ(v4a + v4b, (Vec4{0.0f, 2.0f, 4.0f, 6.0f}));
    ARU_EXPECT_EQ(v4a - v4b, (Vec4{2.0f, 2.0f, 2.0f, 2.0f}));
    ARU_EXPECT_EQ(-v4a, (Vec4{-1.0f, -2.0f, -3.0f, -4.0f}));
    ARU_EXPECT_EQ(v4a * 2.0f, (Vec4{2.0f, 4.0f, 6.0f, 8.0f}));
    ARU_EXPECT_EQ(2.0f * v4a, (Vec4{2.0f, 4.0f, 6.0f, 8.0f}));
    ARU_EXPECT_EQ(v4a / 2.0f, (Vec4{0.5f, 1.0f, 1.5f, 2.0f}));
    v4a += v4b;
    v4a -= v4b;
    v4a *= 4.0f;
    v4a /= 4.0f;
    ARU_EXPECT_EQ(v4a, (Vec4{1.0f, 2.0f, 3.0f, 4.0f}));

    ARU_EXPECT(approxEqual(dot(v4a, v4b), 10.0f));
    ARU_EXPECT(approxEqual(lengthSquared(Vec4{1.0f, 2.0f, 2.0f, 4.0f}), 25.0f));
    ARU_EXPECT(approxEqual(length(Vec4{1.0f, 2.0f, 2.0f, 4.0f}), 5.0f));
    ARU_EXPECT(approxVec4(normalize(Vec4{1.0f, 2.0f, 2.0f, 4.0f}), Vec4{0.2f, 0.4f, 0.4f, 0.8f}));
    ARU_EXPECT_EQ(normalize(Vec4{0.0f, 0.0f, 0.0f, 0.0f}), (Vec4{0.0f, 0.0f, 0.0f, 0.0f}));
    ARU_EXPECT(approxVec4(lerp(Vec4{0.0f, 2.0f, 4.0f, 6.0f}, Vec4{4.0f, 6.0f, 8.0f, 10.0f}, 0.5f), Vec4{2.0f, 4.0f, 6.0f, 8.0f}));
}

ARU_TEST("math.Rect EdgeInsets, half-open contains, intersect, and inset clamping") {
    constexpr auto u = EdgeInsets::uniform(8.0f);
    ARU_EXPECT_EQ(u, (EdgeInsets{8.0f, 8.0f, 8.0f, 8.0f}));
    ARU_EXPECT_EQ(u.horizontalTotal(), 16.0f);
    ARU_EXPECT_EQ(u.verticalTotal(), 16.0f);

    constexpr auto s = EdgeInsets::symmetric(12.0f, 6.0f);
    ARU_EXPECT_EQ(s, (EdgeInsets{12.0f, 6.0f, 12.0f, 6.0f}));
    ARU_EXPECT_EQ(s.horizontalTotal(), 24.0f);
    ARU_EXPECT_EQ(s.verticalTotal(), 12.0f);

    constexpr auto r = Rect{10.0f, 20.0f, 100.0f, 60.0f};
    ARU_EXPECT_EQ(r.right(), 110.0f);
    ARU_EXPECT_EQ(r.bottom(), 80.0f);
    ARU_EXPECT_EQ(r.position(), (Vec2{10.0f, 20.0f}));
    ARU_EXPECT_EQ(r.size(), (Vec2{100.0f, 60.0f}));
    ARU_EXPECT_EQ(r.center(), (Vec2{60.0f, 50.0f}));
    ARU_EXPECT(!r.empty());

    // Half-open [x, right) x [y, bottom)
    ARU_EXPECT(r.contains({10.0f, 20.0f}));
    ARU_EXPECT(r.contains({109.999f, 79.999f}));
    ARU_EXPECT(!r.contains({110.0f, 50.0f}));
    ARU_EXPECT(!r.contains({50.0f, 80.0f}));
    ARU_EXPECT(!r.contains({9.999f, 20.0f}));
    ARU_EXPECT(!r.contains({10.0f, 19.999f}));

    constexpr auto empty_w = Rect{10.0f, 20.0f, 0.0f, 50.0f};
    constexpr auto empty_h = Rect{10.0f, 20.0f, 50.0f, -5.0f};
    ARU_EXPECT(empty_w.empty());
    ARU_EXPECT(empty_h.empty());
    ARU_EXPECT(!empty_w.contains({10.0f, 20.0f}));
    ARU_EXPECT(!empty_h.contains({10.0f, 20.0f}));

    constexpr auto overlap = Rect{50.0f, 40.0f, 100.0f, 100.0f};
    ARU_EXPECT(approxRect(r.intersect(overlap), Rect{50.0f, 40.0f, 60.0f, 40.0f}));

    constexpr auto touching = Rect{110.0f, 20.0f, 50.0f, 60.0f};
    ARU_EXPECT(r.intersect(touching).empty());
    ARU_EXPECT_EQ(r.intersect(touching), (Rect{}));

    constexpr auto disjoint = Rect{200.0f, 200.0f, 20.0f, 20.0f};
    ARU_EXPECT(r.intersect(disjoint).empty());
    ARU_EXPECT(r.intersect(empty_w).empty());

    constexpr auto inset_normal = r.inset(EdgeInsets{5.0f, 10.0f, 15.0f, 20.0f});
    ARU_EXPECT(approxRect(inset_normal, Rect{15.0f, 30.0f, 80.0f, 30.0f}));

    constexpr auto inset_clamped = r.inset(EdgeInsets{60.0f, 40.0f, 60.0f, 40.0f});
    ARU_EXPECT(approxRect(inset_clamped, Rect{70.0f, 60.0f, 0.0f, 0.0f}));
    ARU_EXPECT(inset_clamped.empty());
}

ARU_TEST("math.Mat3 and Mat4 transforms, transpose, lookAt, Vulkan perspective/ortho, and guards") {
    constexpr auto m3_id = Mat3::identity();
    ARU_EXPECT_EQ((m3_id * Vec3{3.0f, -4.0f, 5.0f}), (Vec3{3.0f, -4.0f, 5.0f}));
    ARU_EXPECT_EQ(m3_id * m3_id, m3_id);

    auto m3a = Mat3{};
    m3a[0]   = {2.0f, 0.0f, 0.0f};
    m3a[1]   = {0.0f, 3.0f, 0.0f};
    m3a[2]   = {4.0f, 5.0f, 1.0f};
    auto m3b = Mat3{};
    m3b[0]   = {1.0f, 0.0f, 0.0f};
    m3b[1]   = {0.0f, 1.0f, 0.0f};
    m3b[2]   = {1.0f, 2.0f, 1.0f};
    const auto m3ab = m3a * m3b;
    ARU_EXPECT_EQ((m3ab * Vec3{1.0f, 1.0f, 1.0f}), (m3a * (m3b * Vec3{1.0f, 1.0f, 1.0f})));
    ARU_EXPECT_EQ((m3ab * Vec3{0.0f, 0.0f, 1.0f}), (Vec3{6.0f, 11.0f, 1.0f}));

    constexpr auto m4_id = Mat4::identity();
    ARU_EXPECT_EQ((m4_id * Vec4{1.0f, 2.0f, 3.0f, 1.0f}), (Vec4{1.0f, 2.0f, 3.0f, 1.0f}));

    const auto t = Mat4::translate({5.0f, -3.0f, 10.0f});
    ARU_EXPECT(approxVec4(t * Vec4{1.0f, 2.0f, 3.0f, 1.0f}, Vec4{6.0f, -1.0f, 13.0f, 1.0f}));

    const auto s = Mat4::scale({2.0f, 3.0f, 4.0f});
    ARU_EXPECT(approxVec4(s * Vec4{1.0f, 2.0f, 3.0f, 1.0f}, Vec4{2.0f, 6.0f, 12.0f, 1.0f}));

    const auto rx = Mat4::rotateX(half_pi);
    ARU_EXPECT(approxVec4(rx * Vec4{0.0f, 1.0f, 0.0f, 1.0f}, Vec4{0.0f, 0.0f, 1.0f, 1.0f}));
    const auto ry = Mat4::rotateY(half_pi);
    ARU_EXPECT(approxVec4(ry * Vec4{1.0f, 0.0f, 0.0f, 1.0f}, Vec4{0.0f, 0.0f, -1.0f, 1.0f}));
    const auto rz = Mat4::rotateZ(half_pi);
    ARU_EXPECT(approxVec4(rz * Vec4{1.0f, 0.0f, 0.0f, 1.0f}, Vec4{0.0f, 1.0f, 0.0f, 1.0f}));

    auto tr = Mat4{};
    tr[0]   = {1.0f, 2.0f, 3.0f, 4.0f};
    tr[1]   = {5.0f, 6.0f, 7.0f, 8.0f};
    tr[2]   = {9.0f, 10.0f, 11.0f, 12.0f};
    tr[3]   = {13.0f, 14.0f, 15.0f, 16.0f};
    ARU_EXPECT_EQ(tr.transpose().transpose(), tr);
    ARU_EXPECT_EQ(tr.transpose()[0], (Vec4{1.0f, 5.0f, 9.0f, 13.0f}));
    ARU_EXPECT_EQ(tr.transpose()[3], (Vec4{4.0f, 8.0f, 12.0f, 16.0f}));

    const auto view = Mat4::lookAt({0.0f, 0.0f, 5.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f});
    ARU_EXPECT(approxVec4(view * Vec4{0.0f, 0.0f, 5.0f, 1.0f}, Vec4{0.0f, 0.0f, 0.0f, 1.0f}));
    ARU_EXPECT(approxVec4(view * Vec4{0.0f, 0.0f, 0.0f, 1.0f}, Vec4{0.0f, 0.0f, -5.0f, 1.0f}));
    ARU_EXPECT(approxVec4(view * Vec4{1.0f, 2.0f, 5.0f, 1.0f}, Vec4{1.0f, 2.0f, 0.0f, 1.0f}));

    const auto near_z     = float{0.1f};
    const auto far_z      = float{100.0f};
    const auto persp_flip = Mat4::perspective(toRadians(90.0f), 16.0f / 9.0f, near_z, far_z, true);
    const auto near_ndc_f = transformPoint(persp_flip, {0.0f, 0.0f, -near_z});
    const auto far_ndc_f  = transformPoint(persp_flip, {0.0f, 0.0f, -far_z});
    const auto up_ndc_f   = transformPoint(persp_flip, {0.0f, 1.0f, -1.0f});
    ARU_EXPECT(approxEqual(near_ndc_f.z, 0.0f, 1.0e-4f));
    ARU_EXPECT(approxEqual(far_ndc_f.z, 1.0f, 1.0e-4f));
    ARU_EXPECT(approxEqual(up_ndc_f.y, -1.0f, 1.0e-4f));

    const auto persp_no_flip = Mat4::perspective(toRadians(90.0f), 16.0f / 9.0f, near_z, far_z, false);
    const auto near_ndc_nf   = transformPoint(persp_no_flip, {0.0f, 0.0f, -near_z});
    const auto far_ndc_nf    = transformPoint(persp_no_flip, {0.0f, 0.0f, -far_z});
    const auto up_ndc_nf     = transformPoint(persp_no_flip, {0.0f, 1.0f, -1.0f});
    ARU_EXPECT(approxEqual(near_ndc_nf.z, 0.0f, 1.0e-4f));
    ARU_EXPECT(approxEqual(far_ndc_nf.z, 1.0f, 1.0e-4f));
    ARU_EXPECT(approxEqual(up_ndc_nf.y, 1.0f, 1.0e-4f));

    constexpr auto left   = float{0.0f};
    constexpr auto right  = float{1280.0f};
    constexpr auto top    = float{0.0f};
    constexpr auto bottom = float{720.0f};
    constexpr auto o_near = float{0.5f};
    constexpr auto o_far  = float{50.0f};
    const auto     ortho  = Mat4::ortho(left, right, bottom, top, o_near, o_far);
    ARU_EXPECT(approxEqual(transformPoint(ortho, {left, top, -o_near}).x, -1.0f));
    ARU_EXPECT(approxEqual(transformPoint(ortho, {right, top, -o_near}).x, 1.0f));
    ARU_EXPECT(approxEqual(transformPoint(ortho, {left, top, -o_near}).y, -1.0f));
    ARU_EXPECT(approxEqual(transformPoint(ortho, {left, bottom, -o_near}).y, 1.0f));
    ARU_EXPECT(approxEqual(transformPoint(ortho, {0.0f, 0.0f, -o_near}).z, 0.0f));
    ARU_EXPECT(approxEqual(transformPoint(ortho, {0.0f, 0.0f, -o_far}).z, 1.0f));

    // Zero-denominator guards return identity()
    ARU_EXPECT_EQ(Mat4::perspective(toRadians(60.0f), 0.0f, 0.1f, 100.0f), m4_id);
    ARU_EXPECT_EQ(Mat4::perspective(toRadians(60.0f), 1.0f, 10.0f, 10.0f), m4_id);
    ARU_EXPECT_EQ(Mat4::perspective(0.0f, 1.0f, 0.1f, 100.0f), m4_id);
    ARU_EXPECT_EQ(Mat4::ortho(10.0f, 10.0f, 0.0f, 100.0f, 0.1f, 10.0f), m4_id);
    ARU_EXPECT_EQ(Mat4::ortho(0.0f, 100.0f, 50.0f, 50.0f, 0.1f, 10.0f), m4_id);
    ARU_EXPECT_EQ(Mat4::ortho(0.0f, 100.0f, 100.0f, 0.0f, 5.0f, 5.0f), m4_id);
}

ARU_TEST("math.Quat axis-angle, euler, conjugate, product, toMat4 equivalence, and slerp") {
    constexpr auto q_id = Quat::identity();
    ARU_EXPECT_EQ(q_id, (Quat{0.0f, 0.0f, 0.0f, 1.0f}));
    ARU_EXPECT(approxEqual(q_id.length(), 1.0f));

    // Zero-axis guard returns identity
    ARU_EXPECT_EQ(Quat::fromAxisAngle({0.0f, 0.0f, 0.0f}, half_pi), q_id);
    // Zero-length normalize returns identity
    ARU_EXPECT_EQ((Quat{0.0f, 0.0f, 0.0f, 0.0f}).normalize(), q_id);

    const auto q_non_unit = Quat{0.0f, 0.0f, 0.0f, 2.0f};
    ARU_EXPECT(approxEqual(q_non_unit.length(), 2.0f));
    ARU_EXPECT(approxEqual(q_non_unit.normalize().length(), 1.0f));

    const auto q_yaw_90 = Quat::fromAxisAngle({0.0f, 1.0f, 0.0f}, half_pi);
    ARU_EXPECT(approxVec3(q_yaw_90.rotate({1.0f, 0.0f, 0.0f}), Vec3{0.0f, 0.0f, -1.0f}));
    ARU_EXPECT(approxVec3((q_yaw_90 * q_yaw_90.conjugate()).rotate({1.0f, 2.0f, 3.0f}), Vec3{1.0f, 2.0f, 3.0f}));

    // fromEuler matches Y * X * Z
    const auto pitch_x = toRadians(25.0f);
    const auto yaw_y   = toRadians(-40.0f);
    const auto roll_z  = toRadians(15.0f);
    const auto q_euler = Quat::fromEuler(pitch_x, yaw_y, roll_z);
    const auto q_comp  = Quat::fromAxisAngle({0.0f, 1.0f, 0.0f}, yaw_y) *
                         Quat::fromAxisAngle({1.0f, 0.0f, 0.0f}, pitch_x) *
                         Quat::fromAxisAngle({0.0f, 0.0f, 1.0f}, roll_z);
    ARU_EXPECT(approxQuatEquivalent(q_euler, q_comp, 1.0e-4f));

    const auto mat_euler = q_euler.toMat4();
    const auto mat_comp  = Mat4::rotateY(yaw_y) * Mat4::rotateX(pitch_x) * Mat4::rotateZ(roll_z);
    ARU_EXPECT(approxMat4(mat_euler, mat_comp, 1.0e-4f));

    // toMat4 equivalence with rotate()
    const auto sample      = Vec3{1.25f, -2.5f, 3.75f};
    const auto rot_by_quat = q_euler.rotate(sample);
    const auto rot_by_mat  = mat_euler * Vec4{sample.x, sample.y, sample.z, 1.0f};
    ARU_EXPECT(approxVec3(rot_by_quat, Vec3{rot_by_mat.x, rot_by_mat.y, rot_by_mat.z}, 1.0e-4f));

    // slerp midway
    const auto q_start = Quat::identity();
    const auto q_end   = Quat::fromAxisAngle({0.0f, 1.0f, 0.0f}, half_pi);
    const auto q_mid   = slerp(q_start, q_end, 0.5f);
    ARU_EXPECT(approxQuatEquivalent(q_mid, Quat::fromAxisAngle({0.0f, 1.0f, 0.0f}, half_pi * 0.5f), 1.0e-4f));

    // slerp near-identical (normalized lerp branch, dot > 0.9995f)
    const auto q_near     = Quat::fromAxisAngle({0.0f, 0.0f, 1.0f}, 0.01f);
    const auto q_near_mid = slerp(q_start, q_near, 0.5f);
    ARU_EXPECT(approxEqual(q_near_mid.length(), 1.0f));
    ARU_EXPECT(approxQuatEquivalent(q_near_mid, Quat::fromAxisAngle({0.0f, 0.0f, 1.0f}, 0.005f), 1.0e-4f));

    // slerp antipodal shortest-path (dot < 0 must flip target quaternion)
    const auto q_a         = Quat::fromAxisAngle({0.0f, 1.0f, 0.0f}, 0.2f);
    const auto q_b         = Quat::fromAxisAngle({0.0f, 1.0f, 0.0f}, 0.6f);
    const auto q_b_neg     = Quat{-q_b.x, -q_b.y, -q_b.z, -q_b.w};
    const auto q_short_mid = slerp(q_a, q_b_neg, 0.5f);
    ARU_EXPECT(approxQuatEquivalent(q_short_mid, Quat::fromAxisAngle({0.0f, 1.0f, 0.0f}, 0.4f), 1.0e-4f));
}

int main() {
    return aru::test::runAllTests();
}
