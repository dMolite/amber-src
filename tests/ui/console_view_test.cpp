/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    console_view_test.cpp
 * Purpose: Tests of the console window with the keyboard of Dear ImGui, built
 *          frame by frame without a window or anything drawn.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "ui/console_view.hpp"

#include "core/console.hpp"
#include "core/log_history.hpp"

#include <doctest/doctest.h>
#include <imgui.h>

#include <string>
#include <string_view>
#include <vector>

namespace
{

// A console whose window is drawn into nothing. Its answers are collected.
class CConsoleFixture
{
public:
    CConsoleFixture()
    {
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.DisplaySize = ImVec2(800.0F, 600.0F);
        io.DeltaTime = 1.0F / 60.0F;
        // Takes the place of a renderer that uploads the glyphs.
        io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    }
    ~CConsoleFixture()
    {
        // No renderer owns the textures; Dear ImGui expects them released.
        for (ImTextureData* pTexture : ImGui::GetPlatformIO().Textures)
        {
            pTexture->SetStatus(ImTextureStatus_Destroyed);
        }
        ImGui::DestroyContext();
    }

    CConsoleFixture(const CConsoleFixture&) = delete;
    CConsoleFixture& operator=(const CConsoleFixture&) = delete;
    CConsoleFixture(CConsoleFixture&&) = delete;
    CConsoleFixture& operator=(CConsoleFixture&&) = delete;

    void Frames(int iCount)
    {
        for (int i = 0; i < iCount; ++i)
        {
            ImGui::NewFrame();
            if (m_view.IsVisible())
            {
                m_view.Draw();
            }
            ImGui::Render();
        }
    }

    void Type(const char* szText)
    {
        ImGui::GetIO().AddInputCharactersUTF8(szText);
        Frames(2);
    }

    void PressEnter()
    {
        ImGui::GetIO().AddKeyEvent(ImGuiKey_Enter, true);
        Frames(1);
        ImGui::GetIO().AddKeyEvent(ImGuiKey_Enter, false);
        Frames(3);
    }

    amber::CLogHistory m_history{100};
    std::vector<std::string> m_vecOutput;
    amber::CConsole m_console{[this](amber::ELogLevel, std::string_view strText)
                              { m_vecOutput.emplace_back(strText); }};
    amber::ui::CConsoleView m_view{m_console, m_history};
};

// Long enough to slide open or shut.
constexpr int SLIDE_FRAMES = 20;

} // namespace

TEST_CASE("lines typed into the console window are run by the console")
{
    CConsoleFixture fixture;
    fixture.m_view.Open();
    fixture.Frames(SLIDE_FRAMES);

    fixture.Type("echo one");
    fixture.PressEnter();
    fixture.m_console.RunPending();
    CHECK(fixture.m_vecOutput == std::vector<std::string>{"] echo one", "one"});

    // The line is empty again and keeps the keyboard.
    fixture.m_vecOutput.clear();
    fixture.Type("echo two");
    fixture.PressEnter();
    fixture.m_console.RunPending();
    CHECK(fixture.m_vecOutput == std::vector<std::string>{"] echo two", "two"});
}

TEST_CASE("the console window loses nothing typed right after Enter")
{
    CConsoleFixture fixture;
    fixture.m_view.Open();
    fixture.Frames(SLIDE_FRAMES);
    fixture.Type("echo one");

    ImGui::GetIO().AddKeyEvent(ImGuiKey_Enter, true);
    fixture.Frames(1);
    ImGui::GetIO().AddKeyEvent(ImGuiKey_Enter, false);
    fixture.Type("echo two");
    fixture.PressEnter();
    fixture.m_console.RunPending();
    CHECK(fixture.m_vecOutput == std::vector<std::string>{"] echo one", "one", "] echo two", "two"});
}

TEST_CASE("a closed console window slides shut and takes no text")
{
    CConsoleFixture fixture;
    CHECK_FALSE(fixture.m_view.IsVisible());
    fixture.m_view.Open();
    fixture.Frames(SLIDE_FRAMES);
    CHECK(ImGui::GetIO().WantTextInput);

    fixture.m_view.Close();
    CHECK_FALSE(fixture.m_view.IsOpen());
    CHECK(fixture.m_view.IsVisible());
    fixture.Frames(2);
    CHECK_FALSE(ImGui::GetIO().WantTextInput);
    fixture.Type("lost");
    fixture.Frames(SLIDE_FRAMES);
    CHECK_FALSE(fixture.m_view.IsVisible());

    fixture.m_view.Open();
    fixture.Frames(SLIDE_FRAMES);
    fixture.Type("echo");
    fixture.PressEnter();
    fixture.m_console.RunPending();
    REQUIRE_FALSE(fixture.m_vecOutput.empty());
    CHECK(fixture.m_vecOutput[0] == "] echo");
}

TEST_CASE("the console window shows messages of any length and none after Clear")
{
    CConsoleFixture fixture;
    fixture.m_history.Add({0, amber::ELogLevel::LEVEL_INFO, ""});
    fixture.m_history.Add({0, amber::ELogLevel::LEVEL_WARNING, "two\nlines\n\n"});
    fixture.m_history.Add({0, amber::ELogLevel::LEVEL_ERROR, std::string(1000, 'x') + "   " + std::string(1000, ' ')});
    fixture.m_history.Add({0, amber::ELogLevel::LEVEL_DEBUG, "only for developers"});
    fixture.m_view.Open();
    fixture.Frames(SLIDE_FRAMES);
    CHECK(fixture.m_history.Get().size() == 4);

    CHECK(fixture.m_view.AreDebugMessagesShown() == amber::DEBUG_BUILD);
    for (const bool bShow : {false, true})
    {
        fixture.m_view.ShowDebugMessages(bShow);
        CHECK(fixture.m_view.AreDebugMessagesShown() == bShow);
        fixture.Frames(2);
    }

    fixture.m_view.Clear();
    fixture.Frames(2);
    CHECK(fixture.m_history.Get().empty());
}
