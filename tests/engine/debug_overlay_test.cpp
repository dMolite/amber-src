/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    debug_overlay_test.cpp
 * Purpose: Tests of the bar of the debug overlay and of the windows it opens,
 *          without a level.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "audio/audio_device.hpp"
#include "engine/debug_overlay.hpp"
#include "engine/level_sounds.hpp"
#include "engine/level_triggers.hpp"
#include "engine/trigger_sounds.hpp"
#include "engine/trigger_texts.hpp"
#include "math/vector.hpp"
#include "render/render_context.hpp"
#include "render/view_settings.hpp"
#include "support/imgui_frames.hpp"
#include "toolkit/trigger_rules.hpp"
#include "ui/toggle_button.hpp"
#include "world/trigger_states.hpp"

#include <doctest/doctest.h>
#include <imgui.h>
#include <imgui_internal.h>

#include <array>
#include <optional>
#include <string>

namespace
{

// Behind the button of the menu.
constexpr std::array<const char*, 7> WINDOWS{"Performance", "Placements", "Triggers", "Sounds",
                                             "Selected",    "Hardware",   "Help"};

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
            else
            {
                m_overlay.DrawCorner(m_bFrameRate, m_location);
            }
            ImGui::Render();
        }
    }

    void Click(const std::string& strButton)
    {
        // The buttons stand in a row, as wide as their text.
        const ImGuiStyle& style = ImGui::GetStyle();
        ImVec2 point = style.WindowPadding;
        const auto getWidth = [&style](const char* szButton)
        { return ImGui::CalcTextSize(szButton).x + (2.0F * style.FramePadding.x); };
        const float flMenu = getWidth("Render") + (ImGui::GetFontSize() * amber::ui::MENU_ARROW_SIZE);
        if (strButton == "Render")
        {
            point.x += flMenu * 0.5F;
        }
        else
        {
            point.x += flMenu + style.ItemSpacing.x;
            for (const char* szButton : WINDOWS)
            {
                if (strButton == szButton)
                {
                    point.x += getWidth(szButton) * 0.5F;
                    break;
                }
                point.x += getWidth(szButton) + style.ItemSpacing.x;
            }
        }
        point.y += ImGui::GetFontSize() * 0.5F;
        ClickAt(point);
    }

    void ClickAt(const ImVec2& point)
    {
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

    // The window of the open menu, nullptr while it is closed.
    static const ImGuiWindow* GetMenu()
    {
        const ImVector<ImGuiPopupData>& popups = ImGui::GetCurrentContext()->OpenPopupStack;
        return popups.empty() ? nullptr : popups.front().Window;
    }

    amber::tests::CImGuiFrames m_frames{ImVec2(1280.0F, 720.0F)};
    amber::CRenderContext m_renderContext;
    amber::CAudioDevice m_audio;
    amber::CLevelSounds m_sounds{m_audio};
    amber::CTriggerSounds m_triggerSounds{m_sounds};
    amber::CTriggerTexts m_triggerTexts;
    amber::CLevelTriggers m_levelTriggers{m_audio, m_sounds, m_triggerSounds, m_triggerTexts};
    amber::SViewSettings m_viewSettings;
    amber::SFrameReport m_report;
    // Without the bar.
    bool m_bFrameRate = false;
    std::optional<amber::SVector3> m_location;
    amber::CDebugOverlay m_overlay{m_renderContext, m_audio,        m_sounds, m_triggerSounds,
                                   m_levelTriggers, m_viewSettings, m_report, "1.2.3"};
};

} // namespace

TEST_CASE("the debug overlay starts with the bar alone")
{
    COverlayFixture fixture;
    fixture.Frames(3);
    CHECK(fixture.IsShown("##bar"));
    for (const char* szWindow : WINDOWS)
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
    for (const char* szWindow : WINDOWS)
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

TEST_CASE("the menu stays open while its settings are changed")
{
    COverlayFixture fixture;
    fixture.Frames(3);
    fixture.Click("Render");
    const ImGuiWindow* pMenu = fixture.GetMenu();
    REQUIRE(pMenu != nullptr);
    CHECK(pMenu->Pos.y >= ImGui::FindWindowByName("##bar")->Size.y);

    // The last line, the triggers.
    const ImVec2 triggers(pMenu->Pos.x + pMenu->WindowPadding.x + ImGui::GetFontSize(),
                          pMenu->Pos.y + pMenu->Size.y - pMenu->WindowPadding.y - (ImGui::GetFrameHeight() * 0.5F));
    fixture.ClickAt(triggers);
    CHECK(fixture.m_viewSettings.bTriggers);
    fixture.ClickAt(triggers);
    CHECK(fixture.m_viewSettings == amber::SViewSettings{});
    REQUIRE(fixture.GetMenu() == pMenu);

    // A click beside it is not for the level, only the next one is.
    ImGui::GetIO().AddMousePosEvent(900.0F, 600.0F);
    fixture.Frames(2);
    CHECK(ImGui::GetIO().WantCaptureMouse);
    fixture.ClickAt(ImVec2(900.0F, 600.0F));
    CHECK(fixture.GetMenu() == nullptr);
    CHECK_FALSE(ImGui::GetIO().WantCaptureMouse);
    CHECK(ImGui::GetCurrentContext()->NavWindow == nullptr);
}

TEST_CASE("the menu closes with its button and by the engine")
{
    COverlayFixture fixture;
    fixture.Frames(3);
    CHECK_FALSE(fixture.m_overlay.CloseMenu());
    fixture.Click("Render");
    REQUIRE(fixture.GetMenu() != nullptr);
    fixture.Click("Render");
    CHECK(fixture.GetMenu() == nullptr);

    fixture.Click("Render");
    CHECK(fixture.m_overlay.CloseMenu());
    fixture.Frames(2);
    CHECK(fixture.GetMenu() == nullptr);
    CHECK_FALSE(fixture.m_overlay.CloseMenu());
    CHECK(ImGui::GetCurrentContext()->NavWindow == nullptr);

    // It does not come back with the overlay.
    fixture.Click("Render");
    CHECK(fixture.m_overlay.CloseMenu());
    fixture.Frames(3, false);
    fixture.Frames(3);
    CHECK(fixture.GetMenu() == nullptr);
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
    CHECK_FALSE(fixture.IsShown("##corner"));

    fixture.m_report.dFramesPerSecond = 144.0;
    fixture.m_report.frame.dAverage = 6.94;
    fixture.Click("Selected");
    REQUIRE(fixture.IsShown("##corner"));
    ImGuiWindow* pRate = ImGui::FindWindowByName("##corner");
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
    CHECK_FALSE(fixture.IsShown("##corner"));
    fixture.m_bFrameRate = true;
    fixture.Frames(3, false);
    REQUIRE(fixture.IsShown("##corner"));
    CHECK(pRate->Pos.y == 0.0F);

    // A location stands below it, or alone.
    const float flOneLine = pRate->Size.y;
    fixture.m_location = {-1761.2F, -751.8F, 31.1F};
    fixture.Frames(3, false);
    CHECK(pRate->Size.y > flOneLine * 1.5F);
    fixture.m_bFrameRate = false;
    fixture.Frames(3, false);
    REQUIRE(fixture.IsShown("##corner"));
    CHECK(pRate->Size.y == flOneLine);
}

TEST_CASE("the window of the selection can be opened by the engine")
{
    COverlayFixture fixture;
    fixture.Frames(3);
    fixture.m_overlay.ShowSelection();
    fixture.Frames(2);
    CHECK(fixture.IsShown("Selected"));
}

TEST_CASE("the state of a trigger is told in words")
{
    using amber::toolkit::ETriggerCondition;
    const amber::toolkit::STriggerRule rule{.eCondition = ETriggerCondition::PLAYER_ENTERS};
    CHECK(amber::DescribeTriggerState(rule, {}) == "Fires when the player enters");
    CHECK(amber::DescribeTriggerState(rule, {.iFiresLeft = 1, .uFired = 2, .dPause = 1.3}) ==
          "Fires when the player enters, fired 2 times, 1 left, again in 1.3 s at the earliest");
    CHECK(amber::DescribeTriggerState(rule, {.iFiresLeft = 0, .uFired = 1}) ==
          "Fires when the player enters, fired once, not again");
    CHECK(amber::DescribeTriggerState(rule, {.iFiresLeft = 0}) ==
          "Fires when the player enters, but its count is used up");
    CHECK(amber::DescribeTriggerState(rule, {.eExpression = amber::EExpression::HOLDS, .iFiresLeft = 1}) ==
          "Fires when the player enters and its FireExpression holds, as it does now, 1 left");
    CHECK(amber::DescribeTriggerState(rule, {.eExpression = amber::EExpression::FAILS, .iFiresLeft = 1}) ==
          "Fires when the player enters and its FireExpression holds, which it does not now, 1 left");
    CHECK(amber::DescribeTriggerState(rule, {.eExpression = amber::EExpression::UNKNOWN, .iFiresLeft = 1}) ==
          "Fires when the player enters and its FireExpression holds, which asks for triggers that do not fire yet");
}
