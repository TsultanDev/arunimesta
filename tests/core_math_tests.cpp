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
        const bool same = approxEqual(a.x, b.x, eps) && approxEqual(a.y, b.y, eps) &&
                          approxEqual(a.z, b.z, eps) && approxEqual(a.w, b.w, eps);
        const bool neg  = approxEqual(a.x, -b.x, eps) && approxEqual(a.y, -b.y, eps) &&
                          approxEqual(a.z, -b.z, eps) && approxEqual(a.w, -b.w, eps);
        return same || neg;
    }

    [[nodiscard]] Vec3 transformPoint(const Mat4& m, const Vec3& p) noexcept {
        const Vec4 clip = m * Vec4{p.x, p.y, p.z, 1.0f};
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
static_assert(approxEqual(toRadians(90.0f), halfPi));
static_assert(approxEqual(toDegrees(pi), 180.0f));
static_assert(approxEqual(toDegrees(twoPi), 360.0f));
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
    ARU_EXPECT(approxEqual(toRadians(90.0f), halfPi));
    ARU_EXPECT(approxEqual(toRadians(360.0f), twoPi));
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
    Vec2 v2a{1.0f, 2.0f};
    const Vec2 v2b{3.0f, -4.0f};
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

    Vec3 v3a{1.0f, 2.0f, 3.0f};
    const Vec3 v3b{4.0f, -5.0f, 6.0f};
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

    Vec4 v4a{1.0f, 2.0f, 3.0f, 4.0f};
    const Vec4 v4b{-1.0f, 0.0f, 1.0f, 2.0f};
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
    constexpr EdgeInsets u = EdgeInsets::uniform(8.0f);
    ARU_EXPECT_EQ(u, (EdgeInsets{8.0f, 8.0f, 8.0f, 8.0f}));
    ARU_EXPECT_EQ(u.horizontalTotal(), 16.0f);
    ARU_EXPECT_EQ(u.verticalTotal(), 16.0f);

    constexpr EdgeInsets s = EdgeInsets::symmetric(12.0f, 6.0f);
    ARU_EXPECT_EQ(s, (EdgeInsets{12.0f, 6.0f, 12.0f, 6.0f}));
    ARU_EXPECT_EQ(s.horizontalTotal(), 24.0f);
    ARU_EXPECT_EQ(s.verticalTotal(), 12.0f);

    constexpr Rect r{10.0f, 20.0f, 100.0f, 60.0f};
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

    constexpr Rect emptyW{10.0f, 20.0f, 0.0f, 50.0f};
    constexpr Rect emptyH{10.0f, 20.0f, 50.0f, -5.0f};
    ARU_EXPECT(emptyW.empty());
    ARU_EXPECT(emptyH.empty());
    ARU_EXPECT(!emptyW.contains({10.0f, 20.0f}));
    ARU_EXPECT(!emptyH.contains({10.0f, 20.0f}));

    constexpr Rect overlap{50.0f, 40.0f, 100.0f, 100.0f};
    ARU_EXPECT(approxRect(r.intersect(overlap), Rect{50.0f, 40.0f, 60.0f, 40.0f}));

    constexpr Rect touching{110.0f, 20.0f, 50.0f, 60.0f};
    ARU_EXPECT(r.intersect(touching).empty());
    ARU_EXPECT_EQ(r.intersect(touching), (Rect{}));

    constexpr Rect disjoint{200.0f, 200.0f, 20.0f, 20.0f};
    ARU_EXPECT(r.intersect(disjoint).empty());
    ARU_EXPECT(r.intersect(emptyW).empty());

    constexpr Rect insetNormal = r.inset(EdgeInsets{5.0f, 10.0f, 15.0f, 20.0f});
    ARU_EXPECT(approxRect(insetNormal, Rect{15.0f, 30.0f, 80.0f, 30.0f}));

    constexpr Rect insetClamped = r.inset(EdgeInsets{60.0f, 40.0f, 60.0f, 40.0f});
    ARU_EXPECT(approxRect(insetClamped, Rect{70.0f, 60.0f, 0.0f, 0.0f}));
    ARU_EXPECT(insetClamped.empty());
}

ARU_TEST("math.Mat3 and Mat4 transforms, transpose, lookAt, Vulkan perspective/ortho, and guards") {
    constexpr Mat3 m3Id = Mat3::identity();
    ARU_EXPECT_EQ((m3Id * Vec3{3.0f, -4.0f, 5.0f}), (Vec3{3.0f, -4.0f, 5.0f}));
    ARU_EXPECT_EQ(m3Id * m3Id, m3Id);

    Mat3 m3a{};
    m3a[0] = {2.0f, 0.0f, 0.0f};
    m3a[1] = {0.0f, 3.0f, 0.0f};
    m3a[2] = {4.0f, 5.0f, 1.0f};
    Mat3 m3b{};
    m3b[0] = {1.0f, 0.0f, 0.0f};
    m3b[1] = {0.0f, 1.0f, 0.0f};
    m3b[2] = {1.0f, 2.0f, 1.0f};
    const Mat3 m3ab = m3a * m3b;
    ARU_EXPECT_EQ((m3ab * Vec3{1.0f, 1.0f, 1.0f}), (m3a * (m3b * Vec3{1.0f, 1.0f, 1.0f})));
    ARU_EXPECT_EQ((m3ab * Vec3{0.0f, 0.0f, 1.0f}), (Vec3{6.0f, 11.0f, 1.0f}));

    constexpr Mat4 m4Id = Mat4::identity();
    ARU_EXPECT_EQ((m4Id * Vec4{1.0f, 2.0f, 3.0f, 1.0f}), (Vec4{1.0f, 2.0f, 3.0f, 1.0f}));

    const Mat4 t = Mat4::translate({5.0f, -3.0f, 10.0f});
    ARU_EXPECT(approxVec4(t * Vec4{1.0f, 2.0f, 3.0f, 1.0f}, Vec4{6.0f, -1.0f, 13.0f, 1.0f}));

    const Mat4 s = Mat4::scale({2.0f, 3.0f, 4.0f});
    ARU_EXPECT(approxVec4(s * Vec4{1.0f, 2.0f, 3.0f, 1.0f}, Vec4{2.0f, 6.0f, 12.0f, 1.0f}));

    const Mat4 rx = Mat4::rotateX(halfPi);
    ARU_EXPECT(approxVec4(rx * Vec4{0.0f, 1.0f, 0.0f, 1.0f}, Vec4{0.0f, 0.0f, 1.0f, 1.0f}));
    const Mat4 ry = Mat4::rotateY(halfPi);
    ARU_EXPECT(approxVec4(ry * Vec4{1.0f, 0.0f, 0.0f, 1.0f}, Vec4{0.0f, 0.0f, -1.0f, 1.0f}));
    const Mat4 rz = Mat4::rotateZ(halfPi);
    ARU_EXPECT(approxVec4(rz * Vec4{1.0f, 0.0f, 0.0f, 1.0f}, Vec4{0.0f, 1.0f, 0.0f, 1.0f}));

    Mat4 tr{};
    tr[0] = {1.0f, 2.0f, 3.0f, 4.0f};
    tr[1] = {5.0f, 6.0f, 7.0f, 8.0f};
    tr[2] = {9.0f, 10.0f, 11.0f, 12.0f};
    tr[3] = {13.0f, 14.0f, 15.0f, 16.0f};
    ARU_EXPECT_EQ(tr.transpose().transpose(), tr);
    ARU_EXPECT_EQ(tr.transpose()[0], (Vec4{1.0f, 5.0f, 9.0f, 13.0f}));
    ARU_EXPECT_EQ(tr.transpose()[3], (Vec4{4.0f, 8.0f, 12.0f, 16.0f}));

    const Mat4 view = Mat4::lookAt({0.0f, 0.0f, 5.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f});
    ARU_EXPECT(approxVec4(view * Vec4{0.0f, 0.0f, 5.0f, 1.0f}, Vec4{0.0f, 0.0f, 0.0f, 1.0f}));
    ARU_EXPECT(approxVec4(view * Vec4{0.0f, 0.0f, 0.0f, 1.0f}, Vec4{0.0f, 0.0f, -5.0f, 1.0f}));
    ARU_EXPECT(approxVec4(view * Vec4{1.0f, 2.0f, 5.0f, 1.0f}, Vec4{1.0f, 2.0f, 0.0f, 1.0f}));

    const float nearZ = 0.1f;
    const float farZ  = 100.0f;
    const Mat4  perspFlip = Mat4::perspective(toRadians(90.0f), 16.0f / 9.0f, nearZ, farZ, true);
    const Vec3  nearNdcF  = transformPoint(perspFlip, {0.0f, 0.0f, -nearZ});
    const Vec3  farNdcF   = transformPoint(perspFlip, {0.0f, 0.0f, -farZ});
    const Vec3  upNdcF    = transformPoint(perspFlip, {0.0f, 1.0f, -1.0f});
    ARU_EXPECT(approxEqual(nearNdcF.z, 0.0f, 1.0e-4f));
    ARU_EXPECT(approxEqual(farNdcF.z, 1.0f, 1.0e-4f));
    ARU_EXPECT(approxEqual(upNdcF.y, -1.0f, 1.0e-4f));

    const Mat4 perspNoFlip = Mat4::perspective(toRadians(90.0f), 16.0f / 9.0f, nearZ, farZ, false);
    const Vec3 nearNdcNF   = transformPoint(perspNoFlip, {0.0f, 0.0f, -nearZ});
    const Vec3 farNdcNF    = transformPoint(perspNoFlip, {0.0f, 0.0f, -farZ});
    const Vec3 upNdcNF     = transformPoint(perspNoFlip, {0.0f, 1.0f, -1.0f});
    ARU_EXPECT(approxEqual(nearNdcNF.z, 0.0f, 1.0e-4f));
    ARU_EXPECT(approxEqual(farNdcNF.z, 1.0f, 1.0e-4f));
    ARU_EXPECT(approxEqual(upNdcNF.y, 1.0f, 1.0e-4f));

    constexpr float left   = 0.0f;
    constexpr float right  = 1280.0f;
    constexpr float top    = 0.0f;
    constexpr float bottom = 720.0f;
    constexpr float oNear  = 0.5f;
    constexpr float oFar   = 50.0f;
    const Mat4      ortho  = Mat4::ortho(left, right, bottom, top, oNear, oFar);
    ARU_EXPECT(approxEqual(transformPoint(ortho, {left, top, -oNear}).x, -1.0f));
    ARU_EXPECT(approxEqual(transformPoint(ortho, {right, top, -oNear}).x, 1.0f));
    ARU_EXPECT(approxEqual(transformPoint(ortho, {left, top, -oNear}).y, -1.0f));
    ARU_EXPECT(approxEqual(transformPoint(ortho, {left, bottom, -oNear}).y, 1.0f));
    ARU_EXPECT(approxEqual(transformPoint(ortho, {0.0f, 0.0f, -oNear}).z, 0.0f));
    ARU_EXPECT(approxEqual(transformPoint(ortho, {0.0f, 0.0f, -oFar}).z, 1.0f));

    // Zero-denominator guards return identity()
    ARU_EXPECT_EQ(Mat4::perspective(toRadians(60.0f), 0.0f, 0.1f, 100.0f), m4Id);
    ARU_EXPECT_EQ(Mat4::perspective(toRadians(60.0f), 1.0f, 10.0f, 10.0f), m4Id);
    ARU_EXPECT_EQ(Mat4::perspective(0.0f, 1.0f, 0.1f, 100.0f), m4Id);
    ARU_EXPECT_EQ(Mat4::ortho(10.0f, 10.0f, 0.0f, 100.0f, 0.1f, 10.0f), m4Id);
    ARU_EXPECT_EQ(Mat4::ortho(0.0f, 100.0f, 50.0f, 50.0f, 0.1f, 10.0f), m4Id);
    ARU_EXPECT_EQ(Mat4::ortho(0.0f, 100.0f, 100.0f, 0.0f, 5.0f, 5.0f), m4Id);
}

ARU_TEST("math.Quat axis-angle, euler, conjugate, product, toMat4 equivalence, and slerp") {
    constexpr Quat qId = Quat::identity();
    ARU_EXPECT_EQ(qId, (Quat{0.0f, 0.0f, 0.0f, 1.0f}));
    ARU_EXPECT(approxEqual(qId.length(), 1.0f));

    // Zero-axis guard returns identity
    ARU_EXPECT_EQ(Quat::fromAxisAngle({0.0f, 0.0f, 0.0f}, halfPi), qId);
    // Zero-length normalize returns identity
    ARU_EXPECT_EQ((Quat{0.0f, 0.0f, 0.0f, 0.0f}).normalize(), qId);

    const Quat qNonUnit{0.0f, 0.0f, 0.0f, 2.0f};
    ARU_EXPECT(approxEqual(qNonUnit.length(), 2.0f));
    ARU_EXPECT(approxEqual(qNonUnit.normalize().length(), 1.0f));

    const Quat qYaw90 = Quat::fromAxisAngle({0.0f, 1.0f, 0.0f}, halfPi);
    ARU_EXPECT(approxVec3(qYaw90.rotate({1.0f, 0.0f, 0.0f}), Vec3{0.0f, 0.0f, -1.0f}));
    ARU_EXPECT(approxVec3((qYaw90 * qYaw90.conjugate()).rotate({1.0f, 2.0f, 3.0f}), Vec3{1.0f, 2.0f, 3.0f}));

    // fromEuler matches Y * X * Z
    const float pitchX = toRadians(25.0f);
    const float yawY   = toRadians(-40.0f);
    const float rollZ  = toRadians(15.0f);
    const Quat  qEuler = Quat::fromEuler(pitchX, yawY, rollZ);
    const Quat  qComp  = Quat::fromAxisAngle({0.0f, 1.0f, 0.0f}, yawY) *
                         Quat::fromAxisAngle({1.0f, 0.0f, 0.0f}, pitchX) *
                         Quat::fromAxisAngle({0.0f, 0.0f, 1.0f}, rollZ);
    ARU_EXPECT(approxQuatEquivalent(qEuler, qComp, 1.0e-4f));

    const Mat4 matEuler = qEuler.toMat4();
    const Mat4 matComp  = Mat4::rotateY(yawY) * Mat4::rotateX(pitchX) * Mat4::rotateZ(rollZ);
    ARU_EXPECT(approxMat4(matEuler, matComp, 1.0e-4f));

    // toMat4 equivalence with rotate()
    const Vec3 sample{1.25f, -2.5f, 3.75f};
    const Vec3 rotByQuat = qEuler.rotate(sample);
    const Vec4 rotByMat  = matEuler * Vec4{sample.x, sample.y, sample.z, 1.0f};
    ARU_EXPECT(approxVec3(rotByQuat, Vec3{rotByMat.x, rotByMat.y, rotByMat.z}, 1.0e-4f));

    // slerp midway
    const Quat qStart = Quat::identity();
    const Quat qEnd   = Quat::fromAxisAngle({0.0f, 1.0f, 0.0f}, halfPi);
    const Quat qMid   = slerp(qStart, qEnd, 0.5f);
    ARU_EXPECT(approxQuatEquivalent(qMid, Quat::fromAxisAngle({0.0f, 1.0f, 0.0f}, halfPi * 0.5f), 1.0e-4f));

    // slerp near-identical (normalized lerp branch, dot > 0.9995f)
    const Quat qNear = Quat::fromAxisAngle({0.0f, 0.0f, 1.0f}, 0.01f);
    const Quat qNearMid = slerp(qStart, qNear, 0.5f);
    ARU_EXPECT(approxEqual(qNearMid.length(), 1.0f));
    ARU_EXPECT(approxQuatEquivalent(qNearMid, Quat::fromAxisAngle({0.0f, 0.0f, 1.0f}, 0.005f), 1.0e-4f));

    // slerp antipodal shortest-path (dot < 0 must flip target quaternion)
    const Quat qA    = Quat::fromAxisAngle({0.0f, 1.0f, 0.0f}, 0.2f);
    const Quat qB    = Quat::fromAxisAngle({0.0f, 1.0f, 0.0f}, 0.6f);
    const Quat qBNeg{-qB.x, -qB.y, -qB.z, -qB.w};
    const Quat qShortMid = slerp(qA, qBNeg, 0.5f);
    ARU_EXPECT(approxQuatEquivalent(qShortMid, Quat::fromAxisAngle({0.0f, 1.0f, 0.0f}, 0.4f), 1.0e-4f));
}

int main() {
    return aru::test::runAllTests();
}
