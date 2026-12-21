/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    theme.hpp
 * Purpose: Colors, shapes and fonts of Dear ImGui in the explorer and the
 *          debug overlay of the engine: dark wood with brass and amber, after
 *          the "Schaukasten" mockup.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "core/log.hpp"

#include <imgui.h>

namespace amber::ui
{

// The palette of the mockup, also for panels that color single entries (the
// log, for example).
namespace palette
{

// From a color written as 0xRRGGBB, as in the mockup.
constexpr ImVec4 FromRgb(unsigned uRgb, float flAlpha = 1.0F)
{
    constexpr float MAX_CHANNEL = 255.0F;
    return {static_cast<float>((uRgb >> 16U) & 0xFFU) / MAX_CHANNEL,
            static_cast<float>((uRgb >> 8U) & 0xFFU) / MAX_CHANNEL, static_cast<float>(uRgb & 0xFFU) / MAX_CHANNEL,
            flAlpha};
}

// Wood, from the deepest to the lightest.
constexpr ImVec4 WOOD_DEEP = FromRgb(0x0D0904);
constexpr ImVec4 WOOD_DARK = FromRgb(0x1E150A);
constexpr ImVec4 WOOD = FromRgb(0x24190B);
constexpr ImVec4 WOOD_LIGHT = FromRgb(0x33240F);
constexpr ImVec4 WOOD_RAISED = FromRgb(0x4A3418);
// Metal of the frames.
constexpr ImVec4 BRASS_DIM = FromRgb(0x4A3D27);
constexpr ImVec4 BRASS = FromRgb(0x8D7650);
constexpr ImVec4 BRASS_GOLD = FromRgb(0xA8792C);
constexpr ImVec4 AMBER = FromRgb(0xE0A84A);
// Warnings and errors.
constexpr ImVec4 RUST = FromRgb(0x9A4128);
constexpr ImVec4 RUST_LIGHT = FromRgb(0xB8603F);
// Triggers and the lines to what they name.
constexpr ImVec4 TRIGGER = FromRgb(0xF24DD9);
// The symbols of the triggers that play sounds.
constexpr ImVec4 SOUND = FromRgb(0xB4E65A);
// Text.
constexpr ImVec4 TEXT_BRIGHT = FromRgb(0xFFF3DC);
constexpr ImVec4 TEXT = FromRgb(0xE6DCC6);
constexpr ImVec4 TEXT_MUTED = FromRgb(0xB3A58A);
constexpr ImVec4 TEXT_DISABLED = FromRgb(0x7C705C);

} // namespace palette

// The color of a log message in the log panel and the console.
const ImVec4& LogLevelColor(ELogLevel eLevel);

// Sets the colors and shapes of the current ImGui context. flScale is the
// content scale of the display (1 at 100 %).
void ApplyTheme(float flScale);

// A font loaded from the system: its file and the font, both nullptr when none
// of the expected files is there.
struct SFont
{
    const char* szPath = nullptr;
    ImFont* pFont = nullptr;
};

// Loads the font of the interface. The first font loaded is the default; when
// none is found the built-in font of Dear ImGui stays.
SFont LoadInterfaceFont();

// Loads a font with one width for every character, for the hex view. Call it
// after LoadInterfaceFont, so that it does not become the default.
SFont LoadMonospaceFont();

} // namespace amber::ui
