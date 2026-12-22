/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    debug_overlay_test.cpp
 * Purpose: Tests of the bar of the debug overlay and of the windows it opens,
 *          without a level.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "engine/debug_overlay.hpp"

#include "render/render_context.hpp"
#include "render/view_settings.hpp"
#include "support/imgui_frames.hpp"

#include <doctest/doctest.h>
#include <imgui.h>
#include <imgui_internal.h>

#include <array>
#include <string>

namespace
{

constexpr std::array<const char*, 6> BUTTONS{"Render", "Performance", "Placements", "Selected", "Hardware", "Help"};

class COverlayFixture
{
public:
    void Frames(int iCount, bool bOpen = true)
    {
        for (int i = 0; i < iCount; ++i)
        {
            ImGui::NewFrame();
            if (bOpen)
            {
                m_overlay.Draw(nullptr, nullptr);
            }
            else if (m_bFrameRateAlone)
            {
                m_overlay.DrawFrameRate();
            }
            ImGui::Render();
        }
    }

    void Click(const std::string& strButton)
    {
        // The buttons stand in a row, as wide as their text.
        const ImGuiStyle& style = ImGui::GetStyle();
        ImVec2 point = style.WindowPadding;
        for (const char* szButton : BUTTONS)
        {
            const float flWidth = ImGui::CalcTextSize(szButton).x + (2.0F * style.FramePadding.x);
            if (strButton == szButton)
            {
                point.x += flWidth * 0.5F;
                break;
            }
            point.x += flWidth + style.ItemSpacing.x;
        }
        point.y += ImGui::GetFontSize() * 0.5F;

        ImGuiIO& io = ImGui::GetIO();
        io.AddMousePosEvent(point.x, point.y);
        Frames(2);
        for (const bool bDown : {true, false})
        {
            io.AddMouseButtonEvent(ImGuiMouseButton_Left, bDown);
            Frames(2);
        }
    }

    static bool IsShown(const char* szWindow)
    {
        const ImGuiWindow* pWindow = ImGui::FindWindowByName(szWindow);
        return pWindow != nullptr && pWindow->WasActive;
    }

    amber::tests::CImGuiFrames m_frames{ImVec2(1280.0F, 720.0F)};
    amber::CRenderContext m_renderContext;
    amber::SViewSettings m_viewSettings;
    amber::SFrameReport m_report;
    bool m_bFrameRateAlone = false;
    amber::CDebugOverlay m_overlay{m_renderContext, m_viewSettings, m_report, "1.2.3"};
};

} // namespace

TEST_CASE("the debug overlay starts with the bar alone")
{
    COverlayFixture fixture;
    fixture.Frames(3);
    CHECK(fixture.IsShown("##bar"));
    for (const char* szWindow : BUTTONS)
    {
        CAPTURE(szWindow);
        CHECK_FALSE(fixture.IsShown(szWindow));
    }
    // The console and the windows moved stay below it.
    CHECK(ImGui::GetMainViewport()->WorkPos.y == ImGui::FindWindowByName("##bar")->Size.y);
}

TEST_CASE("the buttons of the bar open and close their windows")
{
    COverlayFixture fixture;
    fixture.Frames(3);
    for (const char* szWindow : BUTTONS)
    {
        CAPTURE(szWindow);
        fixture.Click(szWindow);
        REQUIRE(fixture.IsShown(szWindow));
        CHECK(ImGui::FindWindowByName(szWindow)->Pos.y >= ImGui::FindWindowByName("##bar")->Size.y);
        fixture.Click(szWindow);
        CHECK_FALSE(fixture.IsShown(szWindow));
        // The bar does not keep the keyboard, which an open console wants.
        CHECK(ImGui::GetCurrentContext()->NavWindow == nullptr);
    }
}

TEST_CASE("the debug overlay comes back with the windows it had")
{
    COverlayFixture fixture;
    fixture.Frames(3);
    fixture.Click("Performance");
    fixture.Frames(3, false);
    CHECK_FALSE(fixture.IsShown("##bar"));
    CHECK_FALSE(fixture.IsShown("Performance"));
    fixture.Frames(3);
    CHECK(fixture.IsShown("Performance"));
    CHECK_FALSE(fixture.IsShown("Help"));
}

TEST_CASE("the frame rate stands at the top right")
{
    COverlayFixture fixture;
    fixture.Frames(3);
    // Nothing is measured yet.
    CHECK_FALSE(fixture.IsShown("##frame_rate"));

    fixture.m_report.dFramesPerSecond = 144.0;
    fixture.m_report.frame.dAverage = 6.94;
    fixture.Click("Selected");
    REQUIRE(fixture.IsShown("##frame_rate"));
    ImGuiWindow* pRate = ImGui::FindWindowByName("##frame_rate");
    CHECK(pRate->Pos.y == ImGui::FindWindowByName("##bar")->Size.y);
    CHECK(pRate->Pos.x + pRate->Size.x == ImGui::GetIO().DisplaySize.x);
    // The windows start below it and lie over it once they are moved there.
    ImGuiWindow* pSelected = ImGui::FindWindowByName("Selected");
    CHECK(pSelected->Pos.y >= pRate->Pos.y + pRate->Size.y);
    CHECK(ImGui::FindWindowDisplayIndex(pRate) < ImGui::FindWindowDisplayIndex(pSelected));

    // It leaves the mouse to the level.
    ImGui::GetIO().AddMousePosEvent(pRate->Pos.x + (pRate->Size.x * 0.5F), pRate->Pos.y + (pRate->Size.y * 0.5F));
    fixture.Frames(2);
    CHECK_FALSE(ImGui::GetIO().WantCaptureMouse);

    // Without the bar it moves to the edge of the picture.
    fixture.Frames(3, false);
    CHECK_FALSE(fixture.IsShown("##frame_rate"));
    fixture.m_bFrameRateAlone = true;
    fixture.Frames(3, false);
    REQUIRE(fixture.IsShown("##frame_rate"));
    CHECK(pRate->Pos.y == 0.0F);
}

TEST_CASE("the window of the selection can be opened by the engine")
{
    COverlayFixture fixture;
    fixture.Frames(3);
    fixture.m_overlay.ShowSelection();
    fixture.Frames(2);
    CHECK(fixture.IsShown("Selected"));
}
