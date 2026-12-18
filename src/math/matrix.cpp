/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    matrix.cpp
 * Purpose: Camera matrices.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "math/matrix.hpp"

#include <cmath>
#include <cstddef>

namespace amber
{

SMatrix4 Multiply(const SMatrix4& a, const SMatrix4& b)
{
    SMatrix4 result;
    for (std::size_t uColumn = 0; uColumn < 4; ++uColumn)
    {
        for (std::size_t uRow = 0; uRow < 4; ++uRow)
        {
            float flSum = 0.0F;
            for (std::size_t i = 0; i < 4; ++i)
            {
                flSum += a.flValues[i * 4 + uRow] * b.flValues[uColumn * 4 + i];
            }
            result.flValues[uColumn * 4 + uRow] = flSum;
        }
    }
    return result;
}

SMatrix4 Perspective(float flVerticalFov, float flAspect, float flNear, float flFar)
{
    const float flFocal = 1.0F / std::tan(flVerticalFov * 0.5F);

    SMatrix4 result;
    result.flValues[0] = flFocal / flAspect;
    result.flValues[5] = flFocal;
    result.flValues[10] = (flFar + flNear) / (flNear - flFar);
    result.flValues[11] = -1.0F;
    result.flValues[14] = 2.0F * flFar * flNear / (flNear - flFar);
    return result;
}

SMatrix4 LookAt(const SVector3& eye, const SVector3& target, const SVector3& up)
{
    const SVector3 forward = Normalize(target - eye);
    const SVector3 right = Normalize(Cross(forward, up));
    const SVector3 cameraUp = Cross(right, forward);

    SMatrix4 result;
    result.flValues = {
        right.flX, cameraUp.flX, -forward.flX, 0.0F, right.flY,        cameraUp.flY,        -forward.flY,      0.0F,
        right.flZ, cameraUp.flZ, -forward.flZ, 0.0F, -Dot(right, eye), -Dot(cameraUp, eye), Dot(forward, eye), 1.0F};
    return result;
}

SVector3 TransformPoint(const SMatrix4& matrix, const SVector3& point)
{
    const auto& m = matrix.flValues;
    const SVector3 result = {m[0] * point.flX + m[4] * point.flY + m[8] * point.flZ + m[12],
                             m[1] * point.flX + m[5] * point.flY + m[9] * point.flZ + m[13],
                             m[2] * point.flX + m[6] * point.flY + m[10] * point.flZ + m[14]};
    const float flW = m[3] * point.flX + m[7] * point.flY + m[11] * point.flZ + m[15];
    return flW != 0.0F ? result * (1.0F / flW) : result;
}

SVector3 TransformDirection(const SMatrix4& matrix, const SVector3& direction)
{
    const auto& m = matrix.flValues;
    return {m[0] * direction.flX + m[4] * direction.flY + m[8] * direction.flZ,
            m[1] * direction.flX + m[5] * direction.flY + m[9] * direction.flZ,
            m[2] * direction.flX + m[6] * direction.flY + m[10] * direction.flZ};
}

} // namespace amber
