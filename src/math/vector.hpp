/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    vector.hpp
 * Purpose: Small vector types and the operations the renderer needs.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <cmath>
#include <numbers>

namespace amber
{

constexpr float RADIANS_PER_DEGREE = std::numbers::pi_v<float> / 180.0F;

struct SVector2
{
    float flX;
    float flY;
};

struct SVector3
{
    float flX;
    float flY;
    float flZ;

    bool operator==(const SVector3&) const = default;
};

inline SVector3 operator+(const SVector3& a, const SVector3& b)
{
    return {a.flX + b.flX, a.flY + b.flY, a.flZ + b.flZ};
}

inline SVector3 operator-(const SVector3& a, const SVector3& b)
{
    return {a.flX - b.flX, a.flY - b.flY, a.flZ - b.flZ};
}

inline SVector3 operator*(const SVector3& a, float flScale)
{
    return {a.flX * flScale, a.flY * flScale, a.flZ * flScale};
}

inline float Dot(const SVector3& a, const SVector3& b)
{
    return a.flX * b.flX + a.flY * b.flY + a.flZ * b.flZ;
}

inline SVector3 Cross(const SVector3& a, const SVector3& b)
{
    return {a.flY * b.flZ - a.flZ * b.flY, a.flZ * b.flX - a.flX * b.flZ, a.flX * b.flY - a.flY * b.flX};
}

inline float Length(const SVector3& a)
{
    return std::sqrt(Dot(a, a));
}

// A vector of length 0 stays unchanged.
inline SVector3 Normalize(const SVector3& a)
{
    const float flLength = Length(a);
    return flLength > 0.0F ? a * (1.0F / flLength) : a;
}

} // namespace amber
