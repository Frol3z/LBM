#pragma once

template <typename T>
struct Vec2
{
    T x;
    T y;

    // Vector scaling: Vec2<t> * scalar
    template <typename S>
    Vec2 operator*(S scalar) const
    {
        return {
            static_cast<T>(x * scalar),
            static_cast<T>(y * scalar)};
    }

    Vec2 &operator+=(const Vec2 &other)
    {
        x += other.x;
        y += other.y;
        return *this;
    }

    template <typename S>
    Vec2 &operator/=(S scalar)
    {
        x /= scalar;
        y /= scalar;
        return *this;
    }
};

// float * Vec2<T>
template <typename S, typename T>
Vec2<T> operator*(S scalar, const Vec2<T> &v)
{
    return v * scalar;
}