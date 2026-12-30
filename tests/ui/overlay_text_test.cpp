/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    overlay_text_test.cpp
 * Purpose: Tests of the text over the picture.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "ui/overlay_text.hpp"

#include "support/imgui_frames.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <limits>
#include <string_view>

namespace
{

struct SArea
{
    ImVec2 min{std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
    ImVec2 max{0.0F, 0.0F};
};

// What the text covers in a picture of this size.
SArea Draw(const ImVec2& size, std::string_view strText)
{
    const amber::tests::CImGuiFrames frames(size);
    ImGui::NewFrame();
    ImDrawList& drawList = *ImGui::GetBackgroundDrawList();
    amber::ui::DrawOverlayText(drawList, ImVec2(0.0F, 0.0F), size, strText);
    SArea area;
    for (const ImDrawVert& vertex : drawList.VtxBuffer)
    {
        area.min = ImVec2(std::min(area.min.x, vertex.pos.x), std::min(area.min.y, vertex.pos.y));
        area.max = ImVec2(std::max(area.max.x, vertex.pos.x), std::max(area.max.y, vertex.pos.y));
    }
    ImGui::Render();
    return area;
}

} // namespace

TEST_CASE("the text stands at the top in the middle and takes several lines if it is long")
{
    const SArea line = Draw(ImVec2(1600.0F, 900.0F), "Welcome to Trespasser.");
    CHECK((line.min.x + line.max.x) / 2.0F == doctest::Approx(800.0F).epsilon(0.02));
    CHECK(line.min.y > 0.0F);
    CHECK(line.max.y < 90.0F);

    const SArea lines =
        Draw(ImVec2(1600.0F, 900.0F), "Feel free to practice running and jumping here, until you're ready to move on.");
    CHECK((lines.min.x + lines.max.x) / 2.0F == doctest::Approx(800.0F).epsilon(0.02));
    CHECK(lines.max.y > 90.0F);
    // Not wider than on a picture of 4:3.
    CHECK(lines.max.x - lines.min.x < 1100.0F);
}

TEST_CASE("without a text or a picture nothing is drawn")
{
    CHECK(Draw(ImVec2(1600.0F, 900.0F), "").max.y == 0.0F);
    CHECK(Draw(ImVec2(8.0F, 8.0F), "Welcome").max.y == 0.0F);
}
