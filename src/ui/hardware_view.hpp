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
class CAudioDevice;
class CRenderContext;
} // namespace amber

namespace amber::ui
{

struct SHardwareLine
{
    std::string strName;
    std::string strValue;
};

// Asks the driver, SDL and OpenAL now; needs the created context. Without
// pAudio, for a program without sound, the list says nothing about it.
std::vector<SHardwareLine> DescribeHardware(const CRenderContext& renderContext, const CAudioDevice* pAudio = nullptr);

// One line in the log for each, info unless eLevel says otherwise.
void LogHardware(const std::vector<SHardwareLine>& vecLines, ELogLevel eLevel = ELogLevel::LEVEL_INFO);

// A table, with a button that copies it as text.
void DrawHardware(const std::vector<SHardwareLine>& vecLines);

} // namespace amber::ui
