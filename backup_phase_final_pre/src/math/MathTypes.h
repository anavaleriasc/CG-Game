#pragma once

#include <cmath>

namespace paw {

constexpr float kEpsilon = 1e-6f;
constexpr float kPi = 3.14159265358979323846f;
constexpr float kRadToDeg = 180.0f / kPi;
constexpr float kDegToRad = kPi / 180.0f;

inline bool isFiniteFloat(float value) {
    return std::isfinite(value);
}

inline bool nearlyEqual(float a, float b, float eps = 1e-5f) {
    return std::fabs(a - b) <= eps;
}

template <typename T>
inline T clamp(T value, T minVal, T maxVal) {
    if (minVal > maxVal) {
        const T temp = minVal;
        minVal = maxVal;
        maxVal = temp;
    }
    if (value < minVal) {
        return minVal;
    }
    if (value > maxVal) {
        return maxVal;
    }
    return value;
}

inline float lerp(float a, float b, float t) {
    return a + (b - a) * t;
}

inline float expDamp(float current, float target, float lambda, float dt) {
    if (!isFiniteFloat(dt) || !isFiniteFloat(lambda) || dt <= 0.0f || lambda <= 0.0f) {
        return current;
    }
    const float factor = 1.0f - std::exp(-lambda * dt);
    return lerp(current, target, factor);
}

struct Vec2 {
    float x;
    float y;

    Vec2() : x(0.0f), y(0.0f) {}
    Vec2(float xVal, float yVal) : x(xVal), y(yVal) {}

    Vec2 operator+(const Vec2& rhs) const { return Vec2(x + rhs.x, y + rhs.y); }
    Vec2 operator-(const Vec2& rhs) const { return Vec2(x - rhs.x, y - rhs.y); }
    Vec2 operator-() const { return Vec2(-x, -y); }
    Vec2 operator*(float s) const { return Vec2(x * s, y * s); }

    Vec2 operator/(float s) const {
        if (!isFiniteFloat(s) || std::fabs(s) <= kEpsilon) {
            return Vec2(0.0f, 0.0f);
        }
        return Vec2(x / s, y / s);
    }

    Vec2& operator+=(const Vec2& rhs) {
        x += rhs.x;
        y += rhs.y;
        return *this;
    }

    Vec2& operator-=(const Vec2& rhs) {
        x -= rhs.x;
        y -= rhs.y;
        return *this;
    }

    Vec2& operator*=(float s) {
        x *= s;
        y *= s;
        return *this;
    }

    float lengthSquared() const {
        return x * x + y * y;
    }

    float length() const {
        return std::sqrt(lengthSquared());
    }

    Vec2 normalized() const {
        const float lenSq = lengthSquared();
        if (!isFiniteFloat(lenSq) || lenSq <= kEpsilon * kEpsilon) {
            return Vec2(0.0f, 0.0f);
        }
        const float invLen = 1.0f / std::sqrt(lenSq);
        return Vec2(x * invLen, y * invLen);
    }
};

inline Vec2 operator*(float s, const Vec2& v) {
    return v * s;
}

inline float dot(const Vec2& a, const Vec2& b) {
    return a.x * b.x + a.y * b.y;
}

inline float distanceSquared(const Vec2& a, const Vec2& b) {
    return (b - a).lengthSquared();
}

inline float distance(const Vec2& a, const Vec2& b) {
    return (b - a).length();
}

inline Vec2 lerp(const Vec2& a, const Vec2& b, float t) {
    return Vec2(lerp(a.x, b.x, t), lerp(a.y, b.y, t));
}

inline Vec2 expDamp(const Vec2& current, const Vec2& target, float lambda, float dt) {
    return Vec2(
        expDamp(current.x, target.x, lambda, dt),
        expDamp(current.y, target.y, lambda, dt)
    );
}

struct Vec3 {
    float x;
    float y;
    float z;

    Vec3() : x(0.0f), y(0.0f), z(0.0f) {}
    Vec3(float xVal, float yVal, float zVal) : x(xVal), y(yVal), z(zVal) {}

    Vec3 operator+(const Vec3& rhs) const { return Vec3(x + rhs.x, y + rhs.y, z + rhs.z); }
    Vec3 operator-(const Vec3& rhs) const { return Vec3(x - rhs.x, y - rhs.y, z - rhs.z); }
    Vec3 operator-() const { return Vec3(-x, -y, -z); }
    Vec3 operator*(float s) const { return Vec3(x * s, y * s, z * s); }

    Vec3 operator/(float s) const {
        if (!isFiniteFloat(s) || std::fabs(s) <= kEpsilon) {
            return Vec3(0.0f, 0.0f, 0.0f);
        }
        return Vec3(x / s, y / s, z / s);
    }

    Vec3& operator+=(const Vec3& rhs) {
        x += rhs.x;
        y += rhs.y;
        z += rhs.z;
        return *this;
    }

    Vec3& operator-=(const Vec3& rhs) {
        x -= rhs.x;
        y -= rhs.y;
        z -= rhs.z;
        return *this;
    }

    Vec3& operator*=(float s) {
        x *= s;
        y *= s;
        z *= s;
        return *this;
    }

    float lengthSquared() const {
        return x * x + y * y + z * z;
    }

    float length() const {
        return std::sqrt(lengthSquared());
    }

    Vec3 normalized() const {
        const float lenSq = lengthSquared();
        if (!isFiniteFloat(lenSq) || lenSq <= kEpsilon * kEpsilon) {
            return Vec3(0.0f, 0.0f, 0.0f);
        }
        const float invLen = 1.0f / std::sqrt(lenSq);
        return Vec3(x * invLen, y * invLen, z * invLen);
    }
};

inline Vec3 operator*(float s, const Vec3& v) {
    return v * s;
}

inline float dot(const Vec3& a, const Vec3& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline Vec3 cross(const Vec3& a, const Vec3& b) {
    return Vec3(
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x
    );
}

inline float distanceSquared(const Vec3& a, const Vec3& b) {
    return (b - a).lengthSquared();
}

inline float distance(const Vec3& a, const Vec3& b) {
    return (b - a).length();
}

inline Vec3 lerp(const Vec3& a, const Vec3& b, float t) {
    return Vec3(
        lerp(a.x, b.x, t),
        lerp(a.y, b.y, t),
        lerp(a.z, b.z, t)
    );
}

inline Vec3 expDamp(const Vec3& current, const Vec3& target, float lambda, float dt) {
    return Vec3(
        expDamp(current.x, target.x, lambda, dt),
        expDamp(current.y, target.y, lambda, dt),
        expDamp(current.z, target.z, lambda, dt)
    );
}

struct AABB {
    Vec3 min;
    Vec3 max;

    AABB() : min(0.0f, 0.0f, 0.0f), max(0.0f, 0.0f, 0.0f) {}
    AABB(const Vec3& minPoint, const Vec3& maxPoint) : min(minPoint), max(maxPoint) {}

    static AABB fromMinMax(const Vec3& a, const Vec3& b) {
        return AABB(
            Vec3(
                a.x < b.x ? a.x : b.x,
                a.y < b.y ? a.y : b.y,
                a.z < b.z ? a.z : b.z
            ),
            Vec3(
                a.x > b.x ? a.x : b.x,
                a.y > b.y ? a.y : b.y,
                a.z > b.z ? a.z : b.z
            )
        );
    }

    static AABB fromCenterExtents(const Vec3& center, const Vec3& halfExtents) {
        const Vec3 absExt(
            std::fabs(halfExtents.x),
            std::fabs(halfExtents.y),
            std::fabs(halfExtents.z)
        );
        return AABB(center - absExt, center + absExt);
    }

    bool isValid() const {
        return isFiniteFloat(min.x) && isFiniteFloat(min.y) && isFiniteFloat(min.z) &&
               isFiniteFloat(max.x) && isFiniteFloat(max.y) && isFiniteFloat(max.z) &&
               min.x <= max.x && min.y <= max.y && min.z <= max.z;
    }

    Vec3 center() const {
        return (min + max) * 0.5f;
    }

    Vec3 size() const {
        return max - min;
    }

    Vec3 halfExtents() const {
        return (max - min) * 0.5f;
    }

    bool containsPoint(const Vec3& p) const {
        if (!isValid()) {
            return false;
        }
        return p.x >= min.x && p.x <= max.x &&
               p.y >= min.y && p.y <= max.y &&
               p.z >= min.z && p.z <= max.z;
    }

    bool intersects(const AABB& other) const {
        if (!isValid() || !other.isValid()) {
            return false;
        }
        return min.x <= other.max.x && max.x >= other.min.x &&
               min.y <= other.max.y && max.y >= other.min.y &&
               min.z <= other.max.z && max.z >= other.min.z;
    }
};

inline bool intersects(const AABB& a, const AABB& b) {
    return a.intersects(b);
}

} // namespace paw
