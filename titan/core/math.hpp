// In-house mathematics of the game.
//
// Conventions (the same for physics, world generation and rendering):
//   * right-handed coordinates, Y up, X east, Z south;
//   * local axes of the mech and the camera: +X right, +Y up, -Z forwards;
//   * metres, seconds, kilograms, radians;
//   * column vectors, column-major matrices, transforms read from right to left: M = P * V * W;
//   * a quaternion q = (x, y, z, w) rotates a vector as q v q*;
//   * Vulkan depth lies in [0, 1] and is reversed: 1 is the near plane, 0 is infinity.
#pragma once

#include "core/sync_math.hpp"
#include <algorithm>
#include <stdexcept>
#include <array>
#include <bit>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <numbers>

namespace titan {

template <std::floating_point T>
inline constexpr T kPi = std::numbers::pi_v<T>;

template <std::floating_point T>
constexpr T radians(T degrees) { return degrees * kPi<T> / T(180); }

template <class T>
constexpr T sq(T v) { return v * v; }

template <std::floating_point T>
constexpr T saturate(T v) { return std::clamp(v, T(0), T(1)); }

template <std::floating_point T>
constexpr T lerp(T a, T b, T t) { return a + (b - a) * t; }

template <std::floating_point T>
constexpr T inverseLerp(T a, T b, T v) { return a == b ? T(v >= a) : (v - a) / (b - a); }

template <std::floating_point T>
constexpr T smoothstep(T a, T b, T v) {
    const T t = saturate(inverseLerp(a, b, v));
    return t * t * (T(3) - T(2) * t);
}

// Remainder that always lies in [0, period).
template <std::floating_point T>
T wrap(T v, T period) {
    v = std::fmod(v, period);
    if (v < T(0)) v += period;
    return v >= period ? T(0) : v;
}

// Shortest difference of angles or phases with the given period.
template <std::floating_point T>
T wrapDelta(T to, T from, T period) {
    const T d = wrap(to - from, period);
    return d > period / T(2) ? d - period : d;
}

template <std::floating_point T>
T wrapAngle(T a) { return wrapDelta(a, T(0), T(2) * kPi<T>); }

// Share of an exponential approach to the target during dt, independent of the frame rate.
template <std::floating_point T>
T damp(T rate, T dt) { return T(1) - std::exp(-rate * dt); }

// ---------------------------------------------------------------- vectors

template <std::floating_point T>
struct Vec2T {
    T x{}, y{};

    constexpr Vec2T& operator+=(Vec2T o) { x += o.x; y += o.y; return *this; }
    constexpr Vec2T& operator-=(Vec2T o) { x -= o.x; y -= o.y; return *this; }
    constexpr Vec2T& operator*=(T s) { x *= s; y *= s; return *this; }
    friend constexpr Vec2T operator+(Vec2T a, Vec2T b) { return {a.x + b.x, a.y + b.y}; }
    friend constexpr Vec2T operator-(Vec2T a, Vec2T b) { return {a.x - b.x, a.y - b.y}; }
    friend constexpr Vec2T operator*(Vec2T a, T s) { return {a.x * s, a.y * s}; }
    friend constexpr Vec2T operator*(T s, Vec2T a) { return a * s; }
    friend constexpr Vec2T operator/(Vec2T a, T s) { return a * (T(1) / s); }
    friend constexpr Vec2T operator-(Vec2T a) { return {-a.x, -a.y}; }
    friend constexpr bool operator==(Vec2T, Vec2T) = default;
};

template <std::floating_point T>
constexpr T dot(Vec2T<T> a, Vec2T<T> b) { return a.x * b.x + a.y * b.y; }
template <std::floating_point T>
constexpr T cross(Vec2T<T> a, Vec2T<T> b) { return a.x * b.y - a.y * b.x; }
template <std::floating_point T>
T length(Vec2T<T> a) { return std::sqrt(dot(a, a)); }
template <std::floating_point T>
Vec2T<T> normalize(Vec2T<T> a) {
    const T l = length(a);
    return l > T(0) ? a / l : Vec2T<T>{T(1), T(0)};
}
template <std::floating_point T>
constexpr Vec2T<T> lerp(Vec2T<T> a, Vec2T<T> b, T t) { return a + (b - a) * t; }

template <std::floating_point T>
struct Vec3T {
    T x{}, y{}, z{};

    constexpr Vec3T() = default;
    constexpr Vec3T(T x_, T y_, T z_) : x(x_), y(y_), z(z_) {}
    template <std::floating_point U>
        requires(!std::same_as<U, T>)
    constexpr explicit Vec3T(const Vec3T<U>& o) : x(T(o.x)), y(T(o.y)), z(T(o.z)) {}

    constexpr T& operator[](std::size_t i) { return i == 0 ? x : i == 1 ? y : z; }
    constexpr const T& operator[](std::size_t i) const { return i == 0 ? x : i == 1 ? y : z; }
    constexpr Vec3T& operator+=(const Vec3T& o) { x += o.x; y += o.y; z += o.z; return *this; }
    constexpr Vec3T& operator-=(const Vec3T& o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
    constexpr Vec3T& operator*=(T s) { x *= s; y *= s; z *= s; return *this; }
    friend constexpr Vec3T operator+(const Vec3T& a, const Vec3T& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
    friend constexpr Vec3T operator-(const Vec3T& a, const Vec3T& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
    friend constexpr Vec3T operator*(const Vec3T& a, T s) { return {a.x * s, a.y * s, a.z * s}; }
    friend constexpr Vec3T operator*(T s, const Vec3T& a) { return a * s; }
    friend constexpr Vec3T operator*(const Vec3T& a, const Vec3T& b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
    friend constexpr Vec3T operator/(const Vec3T& a, T s) { return a * (T(1) / s); }
    friend constexpr Vec3T operator-(const Vec3T& a) { return {-a.x, -a.y, -a.z}; }
    friend constexpr bool operator==(const Vec3T&, const Vec3T&) = default;
};

template <std::floating_point T>
constexpr T dot(const Vec3T<T>& a, const Vec3T<T>& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
template <std::floating_point T>
constexpr Vec3T<T> cross(const Vec3T<T>& a, const Vec3T<T>& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
template <std::floating_point T>
constexpr T lengthSq(const Vec3T<T>& a) { return dot(a, a); }
template <std::floating_point T>
T length(const Vec3T<T>& a) { return std::sqrt(dot(a, a)); }
template <std::floating_point T>
T distance(const Vec3T<T>& a, const Vec3T<T>& b) { return length(a - b); }
template <std::floating_point T>
Vec3T<T> normalize(const Vec3T<T>& a, const Vec3T<T>& fallback = {T(0), T(1), T(0)}) {
    const T l = length(a);
    return l > T(1e-12) ? a / l : fallback;
}
template <std::floating_point T>
constexpr Vec3T<T> lerp(const Vec3T<T>& a, const Vec3T<T>& b, T t) { return a + (b - a) * t; }
template <std::floating_point T>
constexpr Vec3T<T> minPerAxis(const Vec3T<T>& a, const Vec3T<T>& b) {
    return {std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z)};
}
template <std::floating_point T>
constexpr Vec3T<T> maxPerAxis(const Vec3T<T>& a, const Vec3T<T>& b) {
    return {std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z)};
}
// Component of the vector in the plane with normal n.
template <std::floating_point T>
constexpr Vec3T<T> rejectFrom(const Vec3T<T>& v, const Vec3T<T>& n) { return v - n * dot(v, n); }
template <std::floating_point T>
bool isFinite(const Vec3T<T>& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

template <std::floating_point T>
struct Vec4T {
    T x{}, y{}, z{}, w{};

    constexpr Vec4T() = default;
    constexpr Vec4T(T x_, T y_, T z_, T w_) : x(x_), y(y_), z(z_), w(w_) {}
    constexpr Vec4T(const Vec3T<T>& v, T w_) : x(v.x), y(v.y), z(v.z), w(w_) {}
    constexpr Vec3T<T> xyz() const { return {x, y, z}; }
    constexpr T& operator[](std::size_t i) { return i == 0 ? x : i == 1 ? y : i == 2 ? z : w; }
    constexpr const T& operator[](std::size_t i) const { return i == 0 ? x : i == 1 ? y : i == 2 ? z : w; }
    friend constexpr Vec4T operator+(const Vec4T& a, const Vec4T& b) { return {a.x + b.x, a.y + b.y, a.z + b.z, a.w + b.w}; }
    friend constexpr Vec4T operator-(const Vec4T& a, const Vec4T& b) { return {a.x - b.x, a.y - b.y, a.z - b.z, a.w - b.w}; }
    friend constexpr Vec4T operator*(const Vec4T& a, T s) { return {a.x * s, a.y * s, a.z * s, a.w * s}; }
};

template <std::floating_point T>
constexpr T dot(const Vec4T<T>& a, const Vec4T<T>& b) { return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w; }
template <std::floating_point T>
constexpr Vec4T<T> lerp(const Vec4T<T>& a, const Vec4T<T>& b, T t) { return a + (b - a) * t; }

// ---------------------------------------------------------------- matrices

template <std::floating_point T>
struct Mat4T {
    std::array<Vec4T<T>, 4> col{Vec4T<T>{T(1), T(0), T(0), T(0)}, Vec4T<T>{T(0), T(1), T(0), T(0)},
                                Vec4T<T>{T(0), T(0), T(1), T(0)}, Vec4T<T>{T(0), T(0), T(0), T(1)}};

    static constexpr Mat4T fromBasis(const Vec3T<T>& x, const Vec3T<T>& y, const Vec3T<T>& z, const Vec3T<T>& origin) {
        return {{{Vec4T<T>{x, T(0)}, Vec4T<T>{y, T(0)}, Vec4T<T>{z, T(0)}, Vec4T<T>{origin, T(1)}}}};
    }
    static constexpr Mat4T translation(const Vec3T<T>& t) {
        return fromBasis({T(1), T(0), T(0)}, {T(0), T(1), T(0)}, {T(0), T(0), T(1)}, t);
    }
    static constexpr Mat4T scale(const Vec3T<T>& s) {
        return fromBasis({s.x, T(0), T(0)}, {T(0), s.y, T(0)}, {T(0), T(0), s.z}, {});
    }
    constexpr Vec4T<T> row(std::size_t i) const { return {col[0][i], col[1][i], col[2][i], col[3][i]}; }
    friend constexpr Vec4T<T> operator*(const Mat4T& m, const Vec4T<T>& v) {
        return m.col[0] * v.x + m.col[1] * v.y + m.col[2] * v.z + m.col[3] * v.w;
    }
    friend constexpr Mat4T operator*(const Mat4T& a, const Mat4T& b) {
        return {{{a * b.col[0], a * b.col[1], a * b.col[2], a * b.col[3]}}};
    }
};

template <std::floating_point T>
constexpr Vec3T<T> transformPoint(const Mat4T<T>& m, const Vec3T<T>& p) { return (m * Vec4T<T>{p, T(1)}).xyz(); }
template <std::floating_point T>
constexpr Vec3T<T> transformVector(const Mat4T<T>& m, const Vec3T<T>& v) { return (m * Vec4T<T>{v, T(0)}).xyz(); }

template <std::floating_point T>
Mat4T<T> inverse(const Mat4T<T>& m) {
    // Gauss-Jordan elimination with pivoting.
    std::array<std::array<T, 8>, 4> a{};
    for (std::size_t r = 0; r < 4; ++r) {
        for (std::size_t c = 0; c < 4; ++c) a[r][c] = m.col[c][r];
        a[r][r + 4] = T(1);
    }
    for (std::size_t c = 0; c < 4; ++c) {
        std::size_t pivot = c;
        for (std::size_t r = c + 1; r < 4; ++r)
            if (std::abs(a[r][c]) > std::abs(a[pivot][c])) pivot = r;
        std::swap(a[c], a[pivot]);
        if (!std::isfinite(a[c][c]) || a[c][c] == T(0)) throw std::domain_error("Singular matrix");
        const T inv = T(1) / a[c][c];
        for (T& v : a[c]) v *= inv;
        for (std::size_t r = 0; r < 4; ++r) {
            if (r == c) continue;
            const T f = a[r][c];
            for (std::size_t k = 0; k < 8; ++k) a[r][k] -= f * a[c][k];
        }
    }
    Mat4T<T> out;
    for (std::size_t r = 0; r < 4; ++r)
        for (std::size_t c = 0; c < 4; ++c) out.col[c][r] = a[r][c + 4];
    return out;
}

// View matrix: the camera at eye looks along forward.
template <std::floating_point T>
Mat4T<T> viewMatrix(const Vec3T<T>& eye, const Vec3T<T>& forward, const Vec3T<T>& upHint) {
    const Vec3T<T> z = normalize(-forward);
    const Vec3T<T> x = normalize(cross(upHint, z), {T(1), T(0), T(0)});
    const Vec3T<T> y = cross(z, x);
    return {{{Vec4T<T>{x.x, y.x, z.x, T(0)}, Vec4T<T>{x.y, y.y, z.y, T(0)}, Vec4T<T>{x.z, y.z, z.z, T(0)},
              Vec4T<T>{-dot(x, eye), -dot(y, eye), -dot(z, eye), T(1)}}}};
}

// Perspective with an infinite far plane and reversed depth; the Vulkan screen Y axis points down.
template <std::floating_point T>
Mat4T<T> perspectiveReversedInfinite(T fovY, T aspect, T nearPlane) {
    const T f = T(1) / std::tan(fovY / T(2));
    Mat4T<T> m;
    m.col[0] = {f / aspect, T(0), T(0), T(0)};
    m.col[1] = {T(0), -f, T(0), T(0)};
    m.col[2] = {T(0), T(0), T(0), T(-1)};
    m.col[3] = {T(0), T(0), nearPlane, T(0)};
    return m;
}

// Orthographic projection for shadow maps: depth is 1 at the near plane and 0 at the far one.
template <std::floating_point T>
Mat4T<T> orthographicReversed(T halfWidth, T halfHeight, T nearPlane, T farPlane) {
    Mat4T<T> m;
    m.col[0] = {T(1) / halfWidth, T(0), T(0), T(0)};
    m.col[1] = {T(0), T(-1) / halfHeight, T(0), T(0)};
    m.col[2] = {T(0), T(0), T(1) / (farPlane - nearPlane), T(0)};
    m.col[3] = {T(0), T(0), farPlane / (farPlane - nearPlane), T(1)};
    return m;
}

// ---------------------------------------------------------------- quaternions

template <std::floating_point T>
struct QuatT {
    T x{}, y{}, z{}, w{T(1)};

    static QuatT axisAngle(const Vec3T<T>& axis, T angle) {
        if constexpr(std::same_as<T,float>) {
            const float s=syncmath::sin(angle*.5f);
            return {axis.x*s,axis.y*s,axis.z*s,syncmath::cos(angle*.5f)};
        } else {
            const T s = std::sin(angle / T(2));
            return {axis.x * s, axis.y * s, axis.z * s, std::cos(angle / T(2))};
        }
    }
    constexpr Vec3T<T> vec() const { return {x, y, z}; }
};

template <std::floating_point T>
constexpr Vec3T<T> rotate(const QuatT<T>& q, const Vec3T<T>& v) {
    const Vec3T<T> t = cross(q.vec(), v) * T(2);
    return v + t * q.w + cross(q.vec(), t);
}

template <std::floating_point T>
constexpr Mat4T<T> toMat4(const QuatT<T>& q, const Vec3T<T>& origin) {
    return Mat4T<T>::fromBasis(rotate(q, Vec3T<T>{T(1), T(0), T(0)}), rotate(q, Vec3T<T>{T(0), T(1), T(0)}), rotate(q, Vec3T<T>{T(0), T(0), T(1)}), origin);
}

// ---------------------------------------------------------------- aliases

using Vec2 = Vec2T<float>;
using Vec3 = Vec3T<float>;
using Vec4 = Vec4T<float>;
using Mat4 = Mat4T<float>;
using Quat = QuatT<float>;

struct Aabb {
    Vec3 lo{1e30f, 1e30f, 1e30f};
    Vec3 hi{-1e30f, -1e30f, -1e30f};

    void add(const Vec3& p) { lo = minPerAxis(lo, p); hi = maxPerAxis(hi, p); }
    void add(const Aabb& b) { lo = minPerAxis(lo, b.lo); hi = maxPerAxis(hi, b.hi); }
    bool valid() const { return lo.x <= hi.x; }
    Vec3 center() const { return (lo + hi) * 0.5f; }
    Vec3 extent() const { return (hi - lo) * 0.5f; }
};

// View frustum: the planes face inwards. With an infinite far plane the sixth one degenerates.
struct Frustum {
    std::array<Vec4, 6> plane{};

    static Frustum fromMatrix(const Mat4& viewProj) {
        const Vec4 r0 = viewProj.row(0), r1 = viewProj.row(1), r2 = viewProj.row(2), r3 = viewProj.row(3);
        Frustum f{{r3 + r0, r3 - r0, r3 + r1, r3 - r1, r3 - r2, r2}};
        for (Vec4& p : f.plane) {
            const float l = length(p.xyz());
            p = l > 1e-6f ? p * (1.0f / l) : Vec4{0, 0, 0, 1};
        }
        return f;
    }
    bool intersects(const Aabb& b) const {
        const Vec3 c = b.center(), e = b.extent();
        return std::ranges::all_of(plane, [&](const Vec4& p) {
            return dot(p.xyz(), c) + p.w + std::abs(p.x) * e.x + std::abs(p.y) * e.y + std::abs(p.z) * e.z >= 0.0f;
        });
    }
    bool intersects(const Vec3& c, float radius) const {
        return std::ranges::all_of(plane, [&](const Vec4& p) { return dot(p.xyz(), c) + p.w >= -radius; });
    }
};

}  // namespace titan
