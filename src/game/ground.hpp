/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    ground.hpp
 * Purpose: What the game asks of the ground figures move on.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <optional>

namespace amber
{

class IGround
{
public:
    virtual ~IGround() = default;

    // Height of the ground at a point seen from above, nothing where there is
    // none.
    virtual std::optional<float> Find(float flX, float flY) const = 0;
};

} // namespace amber
