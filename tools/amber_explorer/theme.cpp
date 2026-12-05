/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    theme.cpp
 * Purpose: Colours, shapes and font of the explorer, see theme.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "theme.hpp"

#include <array>
#include <filesystem>
#include <span>
#include <system_error>

namespace amber::explorer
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

void SetColours(ImGuiStyle& style)
{
    using namespace palette;
    ImVec4* pColours = style.Colors;

    pColours[ImGuiCol_Text] = TEXT;
    pColours[ImGuiCol_TextDisabled] = TEXT_DISABLED;
    pColours[ImGuiCol_TextSelectedBg] = FromRgb(0xE0A84A, 0.35F);
    pColours[ImGuiCol_TextLink] = AMBER;
    pColours[ImGuiCol_InputTextCursor] = AMBER;

    pColours[ImGuiCol_WindowBg] = WOOD_DARK;
    pColours[ImGuiCol_ChildBg] = FromRgb(0x000000, 0.0F);
    pColours[ImGuiCol_PopupBg] = WOOD;
    pColours[ImGuiCol_MenuBarBg] = WOOD;
    pColours[ImGuiCol_Border] = BRASS_DIM;
    pColours[ImGuiCol_BorderShadow] = FromRgb(0x000000, 0.0F);
    pColours[ImGuiCol_ModalWindowDimBg] = FromRgb(0x0D0904, 0.7F);

    pColours[ImGuiCol_TitleBg] = WOOD;
    pColours[ImGuiCol_TitleBgActive] = WOOD_LIGHT;
    pColours[ImGuiCol_TitleBgCollapsed] = WOOD;

    pColours[ImGuiCol_FrameBg] = WOOD_DEEP;
    pColours[ImGuiCol_FrameBgHovered] = WOOD_LIGHT;
    pColours[ImGuiCol_FrameBgActive] = WOOD_RAISED;

    pColours[ImGuiCol_Button] = WOOD_LIGHT;
    pColours[ImGuiCol_ButtonHovered] = WOOD_RAISED;
    pColours[ImGuiCol_ButtonActive] = BRASS_GOLD;

    // Selected entries of lists, trees and menus glow in amber.
    pColours[ImGuiCol_Header] = FromRgb(0xE0A84A, 0.18F);
    pColours[ImGuiCol_HeaderHovered] = FromRgb(0xE0A84A, 0.28F);
    pColours[ImGuiCol_HeaderActive] = FromRgb(0xE0A84A, 0.42F);

    pColours[ImGuiCol_CheckMark] = AMBER;
    pColours[ImGuiCol_SliderGrab] = BRASS_GOLD;
    pColours[ImGuiCol_SliderGrabActive] = AMBER;

    pColours[ImGuiCol_Separator] = BRASS_DIM;
    pColours[ImGuiCol_SeparatorHovered] = BRASS;
    pColours[ImGuiCol_SeparatorActive] = AMBER;
    pColours[ImGuiCol_ResizeGrip] = FromRgb(0x8D7650, 0.25F);
    pColours[ImGuiCol_ResizeGripHovered] = BRASS;
    pColours[ImGuiCol_ResizeGripActive] = AMBER;

    pColours[ImGuiCol_ScrollbarBg] = WOOD_DEEP;
    pColours[ImGuiCol_ScrollbarGrab] = BRASS_DIM;
    pColours[ImGuiCol_ScrollbarGrabHovered] = BRASS;
    pColours[ImGuiCol_ScrollbarGrabActive] = BRASS_GOLD;

    pColours[ImGuiCol_Tab] = WOOD;
    pColours[ImGuiCol_TabHovered] = WOOD_RAISED;
    pColours[ImGuiCol_TabSelected] = WOOD_LIGHT;
    pColours[ImGuiCol_TabSelectedOverline] = AMBER;
    pColours[ImGuiCol_TabDimmed] = WOOD;
    pColours[ImGuiCol_TabDimmedSelected] = WOOD_LIGHT;
    pColours[ImGuiCol_TabDimmedSelectedOverline] = BRASS;

    pColours[ImGuiCol_DockingPreview] = FromRgb(0xE0A84A, 0.45F);
    pColours[ImGuiCol_DockingEmptyBg] = WOOD_DEEP;

    pColours[ImGuiCol_TableHeaderBg] = WOOD_LIGHT;
    pColours[ImGuiCol_TableBorderStrong] = BRASS_DIM;
    pColours[ImGuiCol_TableBorderLight] = WOOD_LIGHT;
    pColours[ImGuiCol_TableRowBg] = FromRgb(0x000000, 0.0F);
    pColours[ImGuiCol_TableRowBgAlt] = FromRgb(0xFFF3DC, 0.03F);
    pColours[ImGuiCol_TreeLines] = BRASS_DIM;

    pColours[ImGuiCol_PlotLines] = TEXT_MUTED;
    pColours[ImGuiCol_PlotLinesHovered] = AMBER;
    pColours[ImGuiCol_PlotHistogram] = BRASS_GOLD;
    pColours[ImGuiCol_PlotHistogramHovered] = AMBER;

    pColours[ImGuiCol_DragDropTarget] = AMBER;
    pColours[ImGuiCol_DragDropTargetBg] = FromRgb(0xE0A84A, 0.12F);
    pColours[ImGuiCol_UnsavedMarker] = RUST_LIGHT;
    pColours[ImGuiCol_NavCursor] = AMBER;
    pColours[ImGuiCol_NavWindowingHighlight] = AMBER;
    pColours[ImGuiCol_NavWindowingDimBg] = FromRgb(0x0D0904, 0.6F);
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

void ApplyTheme(float flScale)
{
    ImGuiStyle& style = ImGui::GetStyle();
    style = ImGuiStyle();
    SetColours(style);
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

} // namespace amber::explorer
