/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    view_choices.cpp
 * Purpose: Radio buttons for the settings of the view, see view_choices.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "ui/view_choices.hpp"

#include <imgui.h>

#include <span>

namespace amber::ui
{

namespace
{

template <typename T> struct SOption
{
    const char* szName;
    const char* szTooltip;
    T eValue;
    bool bPossible = true;
};

// eShown is what is marked; returns true if another option was chosen, which
// is then in eTarget.
template <typename T> bool DrawOptions(const char* szId, std::span<const SOption<T>> options, T eShown, T& eTarget)
{
    bool bChanged = false;
    // Its own ID, as several choices have an Off.
    ImGui::PushID(szId);
    for (const SOption<T>& option : options)
    {
        if (&option != options.data())
        {
            ImGui::SameLine();
        }
        ImGui::BeginDisabled(!option.bPossible);
        if (ImGui::RadioButton(option.szName, option.eValue == eShown) && option.eValue != eShown)
        {
            eTarget = option.eValue;
            bChanged = true;
        }
        ImGui::EndDisabled();
        ImGui::SetItemTooltip("%s", option.szTooltip);
    }
    ImGui::PopID();
    return bChanged;
}

} // namespace

bool DrawStyleChoice(ERenderStyle& eStyle, bool bTextures)
{
    const char* szNoTextures = "The level has no textures";
    const SOption<ERenderStyle> options[]{
        {"Textured", bTextures ? "Textures and colors of the materials" : szNoTextures, ERenderStyle::TEXTURED,
         bTextures},
        {"Colors", bTextures ? "Every texture as its one color, and the colors of the materials" : szNoTextures,
         ERenderStyle::COLORS, bTextures},
        {"Flat", "One color, every triangle evenly lit", ERenderStyle::FLAT},
    };
    return DrawOptions<ERenderStyle>("style", options, bTextures ? eStyle : ERenderStyle::FLAT, eStyle);
}

bool DrawTerrainChoice(SViewSettings& settings, const SViewAbilities& abilities)
{
    const char* szNoTerrain = "The level has no terrain";
    const char* szSurface = abilities.bSurface ? "The ground with the flat objects laid onto it"
                                               : "No surface could be built from the terrain";
    const SOption<ETerrainView> options[]{
        {"Off", abilities.bTerrain ? "No terrain" : szNoTerrain, ETerrainView::OFF, abilities.bTerrain},
        {"Surface", abilities.bTerrain ? szSurface : szNoTerrain, ETerrainView::SURFACE,
         abilities.bTerrain && abilities.bSurface},
        {"Grid", abilities.bTerrain ? "The edges of the terrain cells" : szNoTerrain, ETerrainView::GRID,
         abilities.bTerrain},
    };
    return DrawOptions<ETerrainView>("terrain", options, LimitView(settings, abilities).eTerrainView,
                                     settings.eTerrainView);
}

bool DrawBoundsChoice(SViewSettings& settings)
{
    const SOption<EBoxView> options[]{
        {"Off", "No bounds (X steps through them)", EBoxView::OFF},
        {"Box", "The box around the vertices of every model (X)", EBoxView::COMPUTED},
        {"Hull", "The body the extra points of every model form in the game data; crosses where it is no box (X)",
         EBoxView::HULL},
    };
    return DrawOptions<EBoxView>("bounds", options, settings.eBoxView, settings.eBoxView);
}

} // namespace amber::ui
