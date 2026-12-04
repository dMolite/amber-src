/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    text.hpp
 * Purpose: Small text helpers shared by the tools, the viewer and the explorer.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <string>
#include <string_view>

namespace amber::toolkit
{

// Only A to Z are changed, so that UTF-8 text stays intact.
std::string ToLower(std::string_view strText);

} // namespace amber::toolkit
