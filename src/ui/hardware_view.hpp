/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    hardware_view.hpp
 * Purpose: The graphics card and the computer as a list, for the log, the
 *          debug overlay and the System Info window of the explorer, so that
 *          players can report them with a problem.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "core/log.hpp"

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

// One line in the log for each, info unless eLevel says otherwise.
void LogHardware(const std::vector<SHardwareLine>& vecLines, ELogLevel eLevel = ELogLevel::LEVEL_INFO);

// A table, with a button that copies it as text.
void DrawHardware(const std::vector<SHardwareLine>& vecLines);

} // namespace amber::ui
