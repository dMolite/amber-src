/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    theme.cpp
 * Purpose: Colors, shapes and fonts of Dear ImGui, see theme.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "ui/theme.hpp"

#include <array>
#include <filesystem>
#include <span>
#include <system_error>

namespace amber::ui
{

namespace
{

// Size of the interface text in pixels at 100 %.
constexpr float FONT_SIZE = 18.0F;

// Fonts of the systems, the first one found is used. No font file is part of the
// project.
constexpr std::array<const char*, 4> INTERFACE_FONTS = {
    "C:/Windows/Fonts/segoeui.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
    "/usr/share/fonts/TTF/DejaVuSans.ttf",
    "/usr/share/fonts/dejavu-sans-fonts/DejaVuSans.ttf",
};

// Fonts with one width for every character, for the hex view.
constexpr std::array<const char*, 4> MONOSPACE_FONTS = {
    "C:/Windows/Fonts/consola.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
    "/usr/share/fonts/TTF/DejaVuSansMono.ttf",
    "/usr/share/fonts/dejavu-sans-mono-fonts/DejaVuSansMono.ttf",
};

// Adds the first of the fonts that exists to the atlas.
SFont LoadFirstFont(std::span<const char* const> fonts)
{
    for (const char* szPath : fonts)
    {
        std::error_code error;
        if (!std::filesystem::is_regular_file(szPath, error))
        {
            continue;
        }
        if (ImFont* pFont = ImGui::GetIO().Fonts->AddFontFromFileTTF(szPath, FONT_SIZE))
        {
            return {szPath, pFont};
        }
    }
    return {};
}

void SetColors(ImGuiStyle& style)
{
    using namespace palette;
    ImVec4* pColors = style.Colors;

    pColors[ImGuiCol_Text] = TEXT;
    pColors[ImGuiCol_TextDisabled] = TEXT_DISABLED;
    pColors[ImGuiCol_TextSelectedBg] = FromRgb(0xE0A84A, 0.35F);
    pColors[ImGuiCol_TextLink] = AMBER;
    pColors[ImGuiCol_InputTextCursor] = AMBER;

    pColors[ImGuiCol_WindowBg] = WOOD_DARK;
    pColors[ImGuiCol_ChildBg] = FromRgb(0x000000, 0.0F);
    pColors[ImGuiCol_PopupBg] = WOOD;
    pColors[ImGuiCol_MenuBarBg] = WOOD;
    pColors[ImGuiCol_Border] = BRASS_DIM;
    pColors[ImGuiCol_BorderShadow] = FromRgb(0x000000, 0.0F);
    pColors[ImGuiCol_ModalWindowDimBg] = FromRgb(0x0D0904, 0.7F);

    pColors[ImGuiCol_TitleBg] = WOOD;
    pColors[ImGuiCol_TitleBgActive] = WOOD_LIGHT;
    pColors[ImGuiCol_TitleBgCollapsed] = WOOD;

    pColors[ImGuiCol_FrameBg] = WOOD_DEEP;
    pColors[ImGuiCol_FrameBgHovered] = WOOD_LIGHT;
    pColors[ImGuiCol_FrameBgActive] = WOOD_RAISED;

    pColors[ImGuiCol_Button] = WOOD_LIGHT;
    pColors[ImGuiCol_ButtonHovered] = WOOD_RAISED;
    pColors[ImGuiCol_ButtonActive] = BRASS_GOLD;

    // Selected entries of lists, trees and menus glow in amber.
    pColors[ImGuiCol_Header] = FromRgb(0xE0A84A, 0.18F);
    pColors[ImGuiCol_HeaderHovered] = FromRgb(0xE0A84A, 0.28F);
    pColors[ImGuiCol_HeaderActive] = FromRgb(0xE0A84A, 0.42F);

    pColors[ImGuiCol_CheckMark] = AMBER;
    pColors[ImGuiCol_CheckboxSelectedBg] = WOOD_LIGHT;
    pColors[ImGuiCol_SliderGrab] = BRASS_GOLD;
    pColors[ImGuiCol_SliderGrabActive] = AMBER;

    pColors[ImGuiCol_Separator] = BRASS_DIM;
    pColors[ImGuiCol_SeparatorHovered] = BRASS;
    pColors[ImGuiCol_SeparatorActive] = AMBER;
    pColors[ImGuiCol_ResizeGrip] = FromRgb(0x8D7650, 0.25F);
    pColors[ImGuiCol_ResizeGripHovered] = BRASS;
    pColors[ImGuiCol_ResizeGripActive] = AMBER;

    pColors[ImGuiCol_ScrollbarBg] = WOOD_DEEP;
    pColors[ImGuiCol_ScrollbarGrab] = BRASS_DIM;
    pColors[ImGuiCol_ScrollbarGrabHovered] = BRASS;
    pColors[ImGuiCol_ScrollbarGrabActive] = BRASS_GOLD;

    pColors[ImGuiCol_Tab] = WOOD;
    pColors[ImGuiCol_TabHovered] = WOOD_RAISED;
    pColors[ImGuiCol_TabSelected] = WOOD_LIGHT;
    pColors[ImGuiCol_TabSelectedOverline] = AMBER;
    pColors[ImGuiCol_TabDimmed] = WOOD;
    pColors[ImGuiCol_TabDimmedSelected] = WOOD_LIGHT;
    pColors[ImGuiCol_TabDimmedSelectedOverline] = BRASS;

    pColors[ImGuiCol_DockingPreview] = FromRgb(0xE0A84A, 0.45F);
    pColors[ImGuiCol_DockingEmptyBg] = WOOD_DEEP;

    pColors[ImGuiCol_TableHeaderBg] = WOOD_LIGHT;
    pColors[ImGuiCol_TableBorderStrong] = BRASS_DIM;
    pColors[ImGuiCol_TableBorderLight] = WOOD_LIGHT;
    pColors[ImGuiCol_TableRowBg] = FromRgb(0x000000, 0.0F);
    pColors[ImGuiCol_TableRowBgAlt] = FromRgb(0xFFF3DC, 0.03F);
    pColors[ImGuiCol_TreeLines] = BRASS_DIM;

    pColors[ImGuiCol_PlotLines] = TEXT_MUTED;
    pColors[ImGuiCol_PlotLinesHovered] = AMBER;
    pColors[ImGuiCol_PlotHistogram] = BRASS_GOLD;
    pColors[ImGuiCol_PlotHistogramHovered] = AMBER;

    pColors[ImGuiCol_DragDropTarget] = AMBER;
    pColors[ImGuiCol_DragDropTargetBg] = FromRgb(0xE0A84A, 0.12F);
    pColors[ImGuiCol_UnsavedMarker] = RUST_LIGHT;
    pColors[ImGuiCol_NavCursor] = AMBER;
    pColors[ImGuiCol_NavWindowingHighlight] = AMBER;
    pColors[ImGuiCol_NavWindowingDimBg] = FromRgb(0x0D0904, 0.6F);
}

// Rounded frames with a thin brass edge, as the tiles of the mockup.
void SetShapes(ImGuiStyle& style)
{
    style.WindowRounding = 6.0F;
    style.ChildRounding = 4.0F;
    style.FrameRounding = 4.0F;
    style.PopupRounding = 4.0F;
    style.GrabRounding = 4.0F;
    style.TabRounding = 4.0F;
    style.ScrollbarRounding = 6.0F;
    style.WindowBorderSize = 1.0F;
    style.FrameBorderSize = 1.0F;
    style.PopupBorderSize = 1.0F;
    style.TabBarOverlineSize = 2.0F;
    style.WindowPadding = ImVec2(10.0F, 10.0F);
    style.FramePadding = ImVec2(8.0F, 5.0F);
    style.ItemSpacing = ImVec2(8.0F, 6.0F);
    style.WindowTitleAlign = ImVec2(0.0F, 0.5F);
}

} // namespace

const ImVec4& LogLevelColor(ELogLevel eLevel)
{
    switch (eLevel)
    {
        case ELogLevel::LEVEL_DEBUG:
            return palette::TEXT_DISABLED;
        case ELogLevel::LEVEL_WARNING:
            return palette::AMBER;
        case ELogLevel::LEVEL_ERROR:
            return palette::RUST_LIGHT;
        case ELogLevel::LEVEL_INFO:
            break;
    }
    return palette::TEXT;
}

void ApplyTheme(float flScale)
{
    ImGuiStyle& style = ImGui::GetStyle();
    style = ImGuiStyle();
    SetColors(style);
    SetShapes(style);
    style.FontSizeBase = FONT_SIZE;
    style.ScaleAllSizes(flScale);
    style.FontScaleDpi = flScale;
}

SFont LoadInterfaceFont()
{
    return LoadFirstFont(INTERFACE_FONTS);
}

SFont LoadMonospaceFont()
{
    return LoadFirstFont(MONOSPACE_FONTS);
}

} // namespace amber::ui
