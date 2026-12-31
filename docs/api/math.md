# Referensi API Math — `aru.core:math.*`

Dokumen ini adalah referensi API resmi untuk seluruh partisi matematika 2D/3D pada primary module **`aru.core`** (partisi `:math.*`) yang diekspor ulang melalui `aru.core` dan facade publik **`aru`**. Seluruh deklarasi, konstanta, struct, nilai default, dan signature di bawah mengacu langsung pada implementasi aktual Phase 5B.

> **Konvensi Utama:**
> - Primary module inti adalah **`aru.core`**, dengan partisi `aru.core:math.<Name>`.
> - Namespace C++ yang diekspor adalah **`aru::math`** (**tanpa** prefiks `core::`).
> - Seluruh tipe data bersifat *value type* (`trivially_copyable`, non-polimorfik, tanpa alokasi heap, dan tanpa `handle::`).
> - **Konvensi Matriks & Proyeksi:** Seluruh matriks disimpan dalam tata letak ***column-major*** (`columns[col]`) dengan rentang kedalaman NDC **Vulkan `[0, 1]`** untuk `perspective()` maupun `ortho()`.
> - **Zero Exceptions & Zero Virtualism:** Seluruh fungsi bertanda `[[nodiscard]]` dan `noexcept` (mayoritas `constexpr`).

---

## 1. Ringkasan Modul & Pemetaan File

### Partisi `aru.core:math.*`

Kelima partisi di bawah diekspor ulang oleh [engine/modules/core/lib.cppm](../../engine/modules/core/lib.cppm) (`export module aru.core;`), yang pada gilirannya diekspor ulang oleh facade publik [engine/modules/aru.cppm](../../engine/modules/aru.cppm) (`export module aru;`).

| Partisi | Namespace | File Interface (`.cppm`) | File Implementasi (`.cpp`) | Isi Utama |
| :--- | :--- | :--- | :--- | :--- |
| `aru.core:math.Types` | `aru::math` | [types.cppm](../../engine/modules/core/math/types.cppm) | — (*interface-only*) | `pi`, `twoPi`, `halfPi`, `epsilon`, `toRadians()`, `toDegrees()`, `clamp()`, `lerp()`, `approxEqual()` |
| `aru.core:math.Vec` | `aru::math` | [vec.cppm](../../engine/modules/core/math/vec.cppm) | — (*interface-only*) | `Vec2`, `Vec3`, `Vec4`, operator aritmatika, `dot()`, `lengthSquared()`, `length()`, `normalize()`, `cross()`, `lerp()` |
| `aru.core:math.Rect` | `aru::math` | [rect.cppm](../../engine/modules/core/math/rect.cppm) | — (*interface-only*) | `EdgeInsets`, `Rect` (`contains()`, `intersect()`, `inset()`) |
| `aru.core:math.Mat` | `aru::math` | [mat.cppm](../../engine/modules/core/math/mat.cppm) | — (*interface-only*) | `Mat3`, `Mat4` (*column-major*, `lookAt()`, `perspective()`, `ortho()` Vulkan depth `[0, 1]`) |
| `aru.core:math.Quat` | `aru::math` | [quat.cppm](../../engine/modules/core/math/quat.cppm) | — (*interface-only*) | `Quat` (`fromAxisAngle()`, `fromEuler()` urutan `Y * X * Z`, `rotate()`, `toMat4()`), `slerp()` |

### Grafik Impor Internal

```mermaid
flowchart LR
    Types[":math.Types"]
    Vec[":math.Vec"]
    Rect[":math.Rect"]
    Mat[":math.Mat"]
    Quat[":math.Quat"]

    Types --> Vec
    Vec --> Rect
    Types --> Mat
    Vec --> Mat
    Types --> Quat
    Vec --> Quat
    Mat --> Quat
```

### Cara Mengimpor

Aplikasi dan unit uji yang menautkan target `aru` cukup memakai:

```cpp
import aru;
```

Konsumen internal (seperti `aru_ui`) yang hanya menautkan `aru_core` memakai:

```cpp
import aru.core;
```

---

## 2. `aru.core:math.Types`

Sumber: [engine/modules/core/math/types.cppm](../../engine/modules/core/math/types.cppm) · Namespace: `aru::math`

### Konstanta

```cpp
inline constexpr float pi      = 3.14159265358979323846f;
inline constexpr float twoPi   = pi * 2.0f;
inline constexpr float halfPi  = pi * 0.5f;
inline constexpr float epsilon = 1.0e-5f;
```

### Fungsi Utilitas

```cpp
[[nodiscard]] constexpr float toRadians(float deg) noexcept;
[[nodiscard]] constexpr float toDegrees(float rad) noexcept;

template <typename T>
[[nodiscard]] constexpr T clamp(T value, T minVal, T maxVal) noexcept;

[[nodiscard]] constexpr float lerp(float a, float b, float t) noexcept;
[[nodiscard]] constexpr bool  approxEqual(float a, float b, float eps = epsilon) noexcept;
```

| Simbol | Perilaku |
| :--- | :--- |
| `toRadians(deg)` | Mengonversi derajat ke radian (`deg * (pi / 180.0f)`). |
| `toDegrees(rad)` | Mengonversi radian ke derajat (`rad * (180.0f / pi)`). |
| `clamp(value, minVal, maxVal)` | Membatasi `value` ke rentang tertutup `[minVal, maxVal]`. |
| `lerp(a, b, t)` | Interpolasi linier `a + (b - a) * t` (tanpa clamping `t`). |
| `approxEqual(a, b, eps)` | Mengembalikan `true` jika `|a - b| <= eps` (default `eps = epsilon`). |

---

## 3. `aru.core:math.Vec`

Sumber: [engine/modules/core/math/vec.cppm](../../engine/modules/core/math/vec.cppm) · Namespace: `aru::math` · Impor internal: `:math.Types`

### Tipe Vektor

```cpp
struct Vec2 {
    float x{0.0f};
    float y{0.0f};

    [[nodiscard]] constexpr bool operator==(const Vec2&) const noexcept = default;
    constexpr Vec2& operator+=(const Vec2& rhs) noexcept;
    constexpr Vec2& operator-=(const Vec2& rhs) noexcept;
    constexpr Vec2& operator*=(float scalar) noexcept;
    constexpr Vec2& operator/=(float scalar) noexcept;
};

struct Vec3 {
    float x{0.0f};
    float y{0.0f};
    float z{0.0f};

    [[nodiscard]] constexpr bool operator==(const Vec3&) const noexcept = default;
    constexpr Vec3& operator+=(const Vec3& rhs) noexcept;
    constexpr Vec3& operator-=(const Vec3& rhs) noexcept;
    constexpr Vec3& operator*=(float scalar) noexcept;
    constexpr Vec3& operator/=(float scalar) noexcept;
};

struct Vec4 {
    float x{0.0f};
    float y{0.0f};
    float z{0.0f};
    float w{0.0f};

    [[nodiscard]] constexpr bool operator==(const Vec4&) const noexcept = default;
    constexpr Vec4& operator+=(const Vec4& rhs) noexcept;
    constexpr Vec4& operator-=(const Vec4& rhs) noexcept;
    constexpr Vec4& operator*=(float scalar) noexcept;
    constexpr Vec4& operator/=(float scalar) noexcept;
};
```

### Operator & Fungsi Vektor

Untuk masing-masing `Vec2`, `Vec3`, dan `Vec4` (ditulis sebagai `V`):

```cpp
[[nodiscard]] constexpr V operator+(const V& a, const V& b) noexcept;
[[nodiscard]] constexpr V operator-(const V& a, const V& b) noexcept;
[[nodiscard]] constexpr V operator-(const V& v) noexcept;
[[nodiscard]] constexpr V operator*(const V& v, float scalar) noexcept;
[[nodiscard]] constexpr V operator*(float scalar, const V& v) noexcept;
[[nodiscard]] constexpr V operator/(const V& v, float scalar) noexcept;

[[nodiscard]] constexpr float dot(const V& a, const V& b) noexcept;
[[nodiscard]] constexpr float lengthSquared(const V& v) noexcept;
[[nodiscard]] inline    float length(const V& v) noexcept;
[[nodiscard]] inline    V     normalize(const V& v) noexcept;
[[nodiscard]] constexpr V     lerp(const V& a, const V& b, float t) noexcept;

// Khusus Vec3 (right-handed cross product):
[[nodiscard]] constexpr Vec3 cross(const Vec3& a, const Vec3& b) noexcept;
```

- **Guard panjang nol:** `normalize(v)` mengembalikan vektor nol (`{}`) jika `length(v) <= epsilon`.

---

## 4. `aru.core:math.Rect`

Sumber: [engine/modules/core/math/rect.cppm](../../engine/modules/core/math/rect.cppm) · Namespace: `aru::math` · Impor internal: `:math.Vec`

### `EdgeInsets`

```cpp
struct EdgeInsets {
    float left{0.0f};
    float top{0.0f};
    float right{0.0f};
    float bottom{0.0f};

    [[nodiscard]] static constexpr EdgeInsets uniform(float value) noexcept;
    [[nodiscard]] static constexpr EdgeInsets symmetric(float horizontal, float vertical) noexcept;

    [[nodiscard]] constexpr float horizontalTotal() const noexcept;
    [[nodiscard]] constexpr float verticalTotal() const noexcept;

    [[nodiscard]] constexpr bool operator==(const EdgeInsets&) const noexcept = default;
};
```

### `Rect`

```cpp
struct Rect {
    float x{0.0f};
    float y{0.0f};
    float width{0.0f};
    float height{0.0f};

    [[nodiscard]] constexpr float right() const noexcept;
    [[nodiscard]] constexpr float bottom() const noexcept;
    [[nodiscard]] constexpr Vec2  position() const noexcept;
    [[nodiscard]] constexpr Vec2  size() const noexcept;
    [[nodiscard]] constexpr Vec2  center() const noexcept;
    [[nodiscard]] constexpr bool  empty() const noexcept;

    [[nodiscard]] constexpr bool contains(const Vec2& point) const noexcept;
    [[nodiscard]] constexpr Rect intersect(const Rect& other) const noexcept;
    [[nodiscard]] constexpr Rect inset(const EdgeInsets& padding) const noexcept;

    [[nodiscard]] constexpr bool operator==(const Rect&) const noexcept = default;
};
```

| Metode | Kontrak |
| :--- | :--- |
| `empty()` | Bernilai `true` jika `width <= 0.0f \|\| height <= 0.0f`. |
| `contains(point)` | Menggunakan interval ***half-open*** `[x, right()) × [y, bottom())`. Selalu `false` bila `empty()`. |
| `intersect(other)` | Mengembalikan irisan dua persegi panjang, atau `Rect{}` kosong jika salah satu `empty()` atau hanya bersinggungan tepi (`x1 <= x0 \|\| y1 <= y0`). |
| `inset(padding)` | Menggeser `(x, y)` sebesar `(left, top)` dan mengurangi ukuran dengan `(horizontalTotal(), verticalTotal())`; `width` dan `height` di-*clamp* minimum ke `0.0f`. |

---

## 5. `aru.core:math.Mat`

Sumber: [engine/modules/core/math/mat.cppm](../../engine/modules/core/math/mat.cppm) · Namespace: `aru::math` · Impor internal: `:math.Types`, `:math.Vec`

Seluruh matriks memakai penyimpanan ***column-major***: elemen kolom `c` berada pada `columns[c]` (diakses lewat `m[c]`), dan transformasi vektor menggunakan perkalian kolom `m * v`.

### `Mat3`

```cpp
struct Mat3 {
    std::array<Vec3, 3> columns{};

    [[nodiscard]] constexpr Vec3&       operator[](size_t col) noexcept;
    [[nodiscard]] constexpr const Vec3& operator[](size_t col) const noexcept;
    [[nodiscard]] constexpr bool        operator==(const Mat3&) const noexcept = default;

    [[nodiscard]] static constexpr Mat3 identity() noexcept;
};

[[nodiscard]] constexpr Vec3 operator*(const Mat3& m, const Vec3& v) noexcept;
[[nodiscard]] constexpr Mat3 operator*(const Mat3& a, const Mat3& b) noexcept;
```

### `Mat4`

```cpp
struct Mat4 {
    std::array<Vec4, 4> columns{};

    [[nodiscard]] constexpr Vec4&       operator[](size_t col) noexcept;
    [[nodiscard]] constexpr const Vec4& operator[](size_t col) const noexcept;
    [[nodiscard]] constexpr bool        operator==(const Mat4&) const noexcept = default;

    [[nodiscard]] constexpr Mat4 transpose() const noexcept;

    [[nodiscard]] static constexpr Mat4 identity() noexcept;
    [[nodiscard]] static constexpr Mat4 translate(const Vec3& offset) noexcept;
    [[nodiscard]] static constexpr Mat4 scale(const Vec3& factor) noexcept;
    [[nodiscard]] static inline    Mat4 rotateX(float radians) noexcept;
    [[nodiscard]] static inline    Mat4 rotateY(float radians) noexcept;
    [[nodiscard]] static inline    Mat4 rotateZ(float radians) noexcept;
    [[nodiscard]] static inline    Mat4 lookAt(const Vec3& eye, const Vec3& target, const Vec3& up) noexcept;
    [[nodiscard]] static inline    Mat4 perspective(float fovYRadians, float aspect, float nearZ, float farZ, bool flipY = true) noexcept;
    [[nodiscard]] static constexpr Mat4 ortho(float left, float right, float bottom, float top, float nearZ, float farZ) noexcept;
};

[[nodiscard]] constexpr Vec4 operator*(const Mat4& m, const Vec4& v) noexcept;
[[nodiscard]] constexpr Mat4 operator*(const Mat4& a, const Mat4& b) noexcept;
```

### Kontrak Proyeksi Vulkan NDC Depth `[0, 1]`

- **`Mat4::perspective(fovYRadians, aspect, nearZ, farZ, flipY = true)`:**
  - *Right-handed* view space (kamera menghadap `-Z`), memetakan `-nearZ` ke NDC `z = 0.0f` dan `-farZ` ke NDC `z = 1.0f`.
  - Parameter **`flipY = true`** (default) membalik tanda elemen `m[1].y` menjadi `-f` agar sumbu `+Y` dunia mengarah ke atas pada koordinat viewport Vulkan (sumbu `+Y` *clip-space* mengarah ke bawah). Set `flipY = false` bila pembalikan `Y` ditangani via *negative viewport height* atau kebutuhan backend lain.
  - **Guard penyebut nol:** Mengembalikan `Mat4::identity()` jika `aspect == 0.0f`, `nearZ - farZ == 0.0f`, atau `tan(fovYRadians * 0.5f) == 0.0f`.
- **`Mat4::ortho(left, right, bottom, top, nearZ, farZ)`:**
  - Memetakan `-nearZ` ke NDC `z = 0.0f` dan `-farZ` ke NDC `z = 1.0f`, `left` → `-1.0f`, `right` → `+1.0f`, `bottom` → `-1.0f`, dan `top` → `+1.0f` (untuk UI layar top-down `y = 0` di atas, teruskan `ortho(0.0f, width, height, 0.0f, nearZ, farZ)` sehingga `top = 0` memetakan ke `-1.0f` dan `bottom = height` memetakan ke `+1.0f`).
  - **Guard penyebut nol:** Mengembalikan `Mat4::identity()` jika `right - left == 0.0f`, `bottom - top == 0.0f`, atau `nearZ - farZ == 0.0f`.

---

## 6. `aru.core:math.Quat`

Sumber: [engine/modules/core/math/quat.cppm](../../engine/modules/core/math/quat.cppm) · Namespace: `aru::math` · Impor internal: `:math.Types`, `:math.Vec`, `:math.Mat`

### Struct `Quat`

```cpp
struct Quat {
    float x{0.0f};
    float y{0.0f};
    float z{0.0f};
    float w{1.0f};

    [[nodiscard]] constexpr bool operator==(const Quat&) const noexcept = default;

    [[nodiscard]] static constexpr Quat identity() noexcept;

    [[nodiscard]] constexpr float lengthSquared() const noexcept;
    [[nodiscard]] inline    float length() const noexcept;
    [[nodiscard]] inline    Quat  normalize() const noexcept;
    [[nodiscard]] constexpr Quat  conjugate() const noexcept;
    [[nodiscard]] inline    Vec3  rotate(const Vec3& v) const noexcept;
    [[nodiscard]] inline    Mat4  toMat4() const noexcept;

    [[nodiscard]] static inline Quat fromAxisAngle(const Vec3& axis, float radians) noexcept;
    [[nodiscard]] static inline Quat fromEuler(float pitchX, float yawY, float rollZ) noexcept;
};

[[nodiscard]] constexpr Quat operator*(const Quat& a, const Quat& b) noexcept;
[[nodiscard]] inline    Quat slerp(const Quat& a, const Quat& b, float t) noexcept;
```

### Kontrak Penting

- **Urutan Euler (`fromEuler`):** Menggunakan urutan **`Y * X * Z`** (*Yaw* `Y` × *Pitch* `X` × *Roll* `Z`), lalu dinormalisasi.
- **Konversi matriks (`toMat4`):** Menormalisasi kuaternion terlebih dahulu lalu membangun `Mat4` rotasi *column-major* yang ekuivalen dengan `q.rotate(v)`.
- **Guard degenerasi:** `normalize()` mengembalikan `Quat::identity()` bila `length() <= epsilon`; `fromAxisAngle()` mengembalikan `Quat::identity()` bila panjang sumbu `<= epsilon`.
- **Shortest-path `slerp(a, b, t)`:**
  - Menormalisasi `a` dan `b`, lalu menghitung `cosTheta` (*dot product* 4D).
  - Jika `cosTheta < 0.0f`, `qb` dibalik tandanya (`-qb`) dan `cosTheta` dinegasikan agar interpolasi selalu menempuh busur terpendek (*shortest-path*).
  - Jika `cosTheta > 0.9995f`, beralih ke interpolasi linier ternormalisasi (*nlerp*) untuk menjaga stabilitas numerik sudut sangat kecil.
  - Jika `sinTheta <= epsilon`, mengembalikan `qa` yang sudah ternormalisasi.

---

## 7. Contoh Penggunaan C++23

```cpp
#include <cstdint>

import aru;

int main() {
    using namespace aru::math;

    const Vec3 eye{0.0f, 2.0f, 5.0f};
    const Vec3 target{0.0f, 0.0f, 0.0f};
    const Vec3 up{0.0f, 1.0f, 0.0f};

    const Mat4 view  = Mat4::lookAt(eye, target, up);
    const Mat4 proj  = Mat4::perspective(toRadians(60.0f), 16.0f / 9.0f, 0.1f, 100.0f, true);
    const Mat4 uiMvp = Mat4::ortho(0.0f, 1280.0f, 720.0f, 0.0f, 0.0f, 1.0f);

    const Quat qStart = Quat::identity();
    const Quat qEnd   = Quat::fromEuler(toRadians(15.0f), toRadians(90.0f), 0.0f);
    const Quat qMid   = slerp(qStart, qEnd, 0.5f);
    const Mat4 model  = Mat4::translate({1.0f, 0.0f, -2.0f}) * qMid.toMat4();

    const Mat4 mvp       = proj * view * model;
    const Vec4 clipPoint = mvp * Vec4{0.0f, 0.5f, 0.0f, 1.0f};
    const Vec4 uiOrigin  = uiMvp * Vec4{0.0f, 0.0f, 0.0f, 1.0f};

    constexpr Rect panel{10.0f, 20.0f, 200.0f, 100.0f};
    constexpr Rect inner = panel.inset(EdgeInsets::uniform(8.0f));
    const bool     hit   = inner.contains({50.0f, 50.0f});

    return (hit && clipPoint.w > 0.0f && approxEqual(uiOrigin.x, -1.0f)) ? 0 : 1;
}
```

---

## 8. Status Verifikasi

Unit test [tests/core_math_tests.cpp](../../tests/core_math_tests.cpp) (`aru_core_math_tests`) terverifikasi **5/5 PASS**:

1. `math.Types conversions, clamp, lerp, and approxEqual`
2. `math.Vec operators, dot, length, normalize, cross, and lerp`
3. `math.Rect EdgeInsets, half-open contains, intersect, and inset clamping`
4. `math.Mat3 and Mat4 transforms, transpose, lookAt, Vulkan perspective/ortho, and guards`
5. `math.Quat axis-angle, euler, conjugate, product, toMat4 equivalence, and slerp`

Seluruh tipe (`Vec2`, `Vec3`, `Vec4`, `EdgeInsets`, `Rect`, `Mat3`, `Mat4`, `Quat`) juga diverifikasi dengan `static_assert` sebagai `std::is_trivially_copyable_v` dan `!std::is_polymorphic_v`.

---

## 9. Referensi Terkait

- [AGENTS.md](../../AGENTS.md) — Konvensi modul, hybrid ownership, & aturan kerja
- [Referensi API Base](base.md) — Dokumentasi lengkap `aru.core:base.*` & facade `aru`
- [Referensi API Windowing](windowing.md) — Dokumentasi lengkap `aru.core:windowing.*`
- [Referensi API Graphics](graphics.md) — Dokumentasi lengkap `aru.core:graphics.*`
- [Referensi API UI](ui.md) — Dokumentasi lengkap `aru.ui` (*headless core*)
- [Panduan Build](../building.md) — Prasyarat, preset CMake, target, & troubleshooting
- [Arsitektur Besar](../architecture.md) — Desain 5-layer & model modul C++23
- [Coding Style](../coding-style.md) — Konvensi penamaan, formatting, & anatomi `.cppm` / `.cpp`
- [Roadmap Phase 0–7](../roadmap.md) — Status pengembangan lintas fase
