/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    hardware_view.hpp
 * Purpose: The graphics card and the computer as a list, for the log, the
 *          debug overlay and the options of the explorer, so that players
 *          can report them with a problem.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <string>
#include <vector>

namespace amber
{
class CRenderContext;
}

namespace amber::ui
{

struct SHardwareLine
{
    std::string strName;
    std::string strValue;
};

// Asks the driver and SDL now; needs the created context.
std::vector<SHardwareLine> DescribeHardware(const CRenderContext& renderContext);

// One info line in the log for each.
void LogHardware(const std::vector<SHardwareLine>& vecLines);

// A table, with a button that copies it as text.
void DrawHardware(const std::vector<SHardwareLine>& vecLines);

} // namespace amber::ui
