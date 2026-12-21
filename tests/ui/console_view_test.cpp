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
#include <utility>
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
        // The clipboard of the system stays as it is.
        ImGuiPlatformIO& platform = ImGui::GetPlatformIO();
        platform.Platform_ClipboardUserData = &m_strClipboard;
        platform.Platform_GetClipboardTextFn = [](ImGuiContext*) -> const char*
        { return static_cast<std::string*>(ImGui::GetPlatformIO().Platform_ClipboardUserData)->c_str(); };
        platform.Platform_SetClipboardTextFn = [](ImGuiContext*, const char* szText)
        { *static_cast<std::string*>(ImGui::GetPlatformIO().Platform_ClipboardUserData) = szText; };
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

    // modifier may be one of ImGuiMod_ to hold with the key.
    void Press(ImGuiKey eKey, ImGuiKey eModifier = ImGuiKey_None)
    {
        ImGuiIO& io = ImGui::GetIO();
        for (const bool bDown : {true, false})
        {
            if (eModifier != ImGuiKey_None)
            {
                io.AddKeyEvent(eModifier, bDown);
            }
            io.AddKeyEvent(eKey, bDown);
            Frames(3);
        }
    }

    void PressEnter()
    {
        Press(ImGuiKey_Enter);
    }

    // The mouse goes from one point to the other with the button held.
    void Drag(ImVec2 from, ImVec2 to)
    {
        ImGuiIO& io = ImGui::GetIO();
        io.AddMousePosEvent(from.x, from.y);
        io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
        Frames(2);
        io.AddMousePosEvent(to.x, to.y);
        Frames(2);
        io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
        Frames(3);
    }

    // Clicks the suggestion in a row of the box below the console.
    void ClickRow(int iRow)
    {
        const ImVec2 point = RowPoint(iRow);
        Drag(point, point);
        // The line gets the keyboard back.
        Frames(3);
    }

    // What the line holds, by sending it.
    std::string SendLine()
    {
        m_vecOutput.clear();
        PressEnter();
        m_console.RunPending();
        return m_vecOutput.empty() ? std::string("nothing sent") : m_vecOutput.front().substr(2);
    }

    void AddMessage(std::string strText)
    {
        m_history.Add({0, amber::ELogLevel::LEVEL_INFO, std::move(strText)});
    }

    static ImVec2 RowPoint(int iRow)
    {
        const float flTop = ImGui::GetIO().DisplaySize.y * 0.5F + ImGui::GetStyle().WindowPadding.y;
        return {40.0F, flTop + (static_cast<float>(iRow) + 0.5F) * ImGui::GetFontSize()};
    }

    std::string m_strClipboard;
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

    CHECK(fixture.m_view.GetLog().AreDebugMessagesShown() == amber::DEBUG_BUILD);
    for (const bool bShow : {false, true})
    {
        fixture.m_view.GetLog().ShowDebugMessages(bShow);
        CHECK(fixture.m_view.GetLog().AreDebugMessagesShown() == bShow);
        fixture.Frames(2);
    }

    fixture.m_view.GetLog().Clear();
    fixture.Frames(2);
    CHECK(fixture.m_history.Get().empty());
}

TEST_CASE("the arrow keys bring back earlier lines and the one being typed")
{
    CConsoleFixture fixture;
    fixture.m_view.Open();
    fixture.Frames(SLIDE_FRAMES);
    for (const char* szLine : {"echo 1", "echo 2", "echo 2"})
    {
        fixture.Type(szLine);
        fixture.PressEnter();
    }
    fixture.Type("12");
    fixture.Press(ImGuiKey_UpArrow);
    fixture.Press(ImGuiKey_UpArrow);
    // Stops at the oldest; the repeated line is kept once.
    fixture.Press(ImGuiKey_UpArrow);
    fixture.m_console.RunPending();
    CHECK(fixture.SendLine() == "echo 1");

    fixture.Type("ho");
    fixture.Press(ImGuiKey_UpArrow);
    fixture.Press(ImGuiKey_UpArrow);
    fixture.Press(ImGuiKey_DownArrow);
    fixture.Press(ImGuiKey_DownArrow);
    fixture.Press(ImGuiKey_DownArrow);
    fixture.Type("!");
    CHECK(fixture.SendLine() == "ho!");
}

TEST_CASE("Tab completes a name and goes through the suggestions")
{
    CConsoleFixture fixture;
    bool bFog = true;
    bool bForest = true;
    bool bSky = true;
    fixture.m_console.AddSwitch("r_fog", "Fog", bFog);
    fixture.m_console.AddSwitch("r_forest", "Forest", bForest);
    fixture.m_console.AddSwitch("r_sky", "Sky", bSky);
    fixture.m_view.Open();
    fixture.Frames(SLIDE_FRAMES);

    // Only one is possible: complete, and ready for the value.
    fixture.Type("R_S");
    fixture.Press(ImGuiKey_Tab);
    fixture.Type("0");
    CHECK(fixture.SendLine() == "r_sky 0");
    CHECK_FALSE(bSky);

    // As far as both agree, then one after the other and around.
    fixture.Type("r_f");
    fixture.Press(ImGuiKey_Tab);
    CHECK(fixture.SendLine() == "r_fo");
    const auto PressTabs = [&fixture](int iCount)
    {
        fixture.Type("r_fo");
        for (int i = 0; i < iCount; ++i)
        {
            fixture.Press(ImGuiKey_Tab);
        }
        return fixture.SendLine();
    };
    CHECK(PressTabs(1) == "r_fog");
    CHECK(PressTabs(2) == "r_forest");
    CHECK(PressTabs(3) == "r_fog");

    fixture.Type("r_fo");
    fixture.Press(ImGuiKey_Tab, ImGuiMod_Shift);
    CHECK(fixture.SendLine() == "r_forest");

    // The names a command takes, too.
    fixture.Type("toggle r_fo");
    fixture.Press(ImGuiKey_Tab);
    fixture.Press(ImGuiKey_Tab);
    CHECK(fixture.SendLine() == "toggle r_forest");

    // Nothing fits.
    fixture.Type("raptor");
    fixture.Press(ImGuiKey_Tab);
    CHECK(fixture.SendLine() == "raptor");
}

TEST_CASE("the arrow keys go through the suggestions while there are any")
{
    CConsoleFixture fixture;
    fixture.m_console.AddCommand(
        "map <name>", "Opens a level", [](amber::ConsoleArguments) {},
        [] { return std::vector<std::string>{"as", "be", "big tree", "lab"}; });
    fixture.m_view.Open();
    fixture.Frames(SLIDE_FRAMES);
    const auto TypeAndPress = [&fixture](const char* szText, ImGuiKey eKey, int iCount)
    {
        fixture.Type(szText);
        for (int i = 0; i < iCount; ++i)
        {
            fixture.Press(eKey);
        }
        return fixture.SendLine();
    };
    CHECK(TypeAndPress("map ", ImGuiKey_DownArrow, 1) == "map as");
    CHECK(TypeAndPress("map ", ImGuiKey_DownArrow, 3) == "map \"big tree\"");
    CHECK(TypeAndPress("map ", ImGuiKey_DownArrow, 5) == "map as");
    CHECK(TypeAndPress("map ", ImGuiKey_UpArrow, 1) == "map lab");
    CHECK(TypeAndPress("map b", ImGuiKey_UpArrow, 2) == "map be");

    // An earlier line gets no suggestions, so the keys go on to the next one.
    CHECK(TypeAndPress("", ImGuiKey_UpArrow, 2) == "map lab");
    // Editing it brings them back.
    fixture.Press(ImGuiKey_UpArrow);
    fixture.Press(ImGuiKey_Backspace);
    fixture.Press(ImGuiKey_DownArrow);
    CHECK(fixture.SendLine() == "map lab");
    // Tab still completes it.
    fixture.Type("ma");
    CHECK(fixture.SendLine() == "ma");
    fixture.Press(ImGuiKey_UpArrow);
    fixture.Press(ImGuiKey_Tab);
    CHECK(fixture.SendLine() == "map ");

    // The only suggestion stands in the line already.
    fixture.Type("map as");
    fixture.Press(ImGuiKey_UpArrow);
    CHECK(fixture.SendLine() == "map ");
}

TEST_CASE("suggestions can be clicked with the mouse")
{
    CConsoleFixture fixture;
    fixture.m_console.AddCommand(
        "goto <name>", "Flies there", [](amber::ConsoleArguments) {},
        []
        {
            std::vector<std::string> vecNames;
            for (char c = 'a'; c <= 't'; ++c)
            {
                vecNames.emplace_back(3, c);
            }
            return vecNames;
        });
    fixture.m_view.Open();
    fixture.Frames(SLIDE_FRAMES);

    // A name of a command is ready for its argument, which can be clicked too.
    fixture.Type("got");
    fixture.ClickRow(0);
    fixture.ClickRow(2);
    fixture.Type("x");
    CHECK(fixture.SendLine() == "goto ccc x");

    // The row below them only counts. The line keeps the keyboard.
    fixture.Type("goto ");
    fixture.ClickRow(8);
    fixture.Type("z");
    CHECK(fixture.SendLine() == "goto z");

    // The marked one is in view, here in the last row.
    fixture.Type("goto ");
    for (int i = 0; i < 10; ++i)
    {
        fixture.Press(ImGuiKey_DownArrow);
    }
    fixture.ClickRow(6);
    CHECK(fixture.SendLine() == "goto iii ");
}

TEST_CASE("Tab completes in the middle of a line and never beyond its end")
{
    CConsoleFixture fixture;
    fixture.m_view.Open();
    fixture.Frames(SLIDE_FRAMES);
    fixture.Type("ec one");
    for (int i = 0; i < 4; ++i)
    {
        fixture.Press(ImGuiKey_LeftArrow);
    }
    fixture.Press(ImGuiKey_Tab);
    CHECK(fixture.SendLine() == "echo  one");

    const std::string strLong = "help " + std::string(248, ' ') + "e";
    fixture.Type(strLong.c_str());
    fixture.Press(ImGuiKey_Tab);
    CHECK(fixture.SendLine() == strLong);
}

TEST_CASE("text of the log can be selected and copied")
{
    CConsoleFixture fixture;
    const std::string strLong = std::string(150, 'a') + "   " + std::string(150, 'b');
    fixture.AddMessage("first");
    fixture.AddMessage(strLong);
    fixture.AddMessage("gr\xC3\xBC\xC3\x9F"
                       "e");
    fixture.m_view.Open();
    fixture.Frames(SLIDE_FRAMES);
    fixture.Type("typed");

    // Everything, with the long message in one line.
    fixture.Drag(ImVec2(9.0F, 9.0F), ImVec2(700.0F, 280.0F));
    CHECK(fixture.m_view.GetLog().GetSelectedText() == "first\n" + strLong +
                                                           "\ngr\xC3\xBC\xC3\x9F"
                                                           "e");
    fixture.Press(ImGuiKey_C, ImGuiMod_Ctrl);
    CHECK(fixture.m_strClipboard == fixture.m_view.GetLog().GetSelectedText());
    // Upwards it is the same.
    fixture.Drag(ImVec2(700.0F, 200.0F), ImVec2(9.0F, 9.0F));
    CHECK(fixture.m_view.GetLog().GetSelectedText().size() == 5 + 1 + strLong.size() + 1 + 7);

    // The line goes on where it was.
    fixture.Type("!");
    CHECK(fixture.m_view.GetLog().HasSelection());

    // Text selected in the line is meant instead.
    fixture.Press(ImGuiKey_A, ImGuiMod_Ctrl);
    CHECK_FALSE(fixture.m_view.GetLog().HasSelection());
    fixture.Press(ImGuiKey_C, ImGuiMod_Ctrl);
    CHECK(fixture.m_strClipboard == "typed!");
    CHECK(fixture.SendLine() == "typed!");

    // A click alone selects nothing.
    fixture.Drag(ImVec2(20.0F, 12.0F), ImVec2(20.0F, 12.0F));
    CHECK_FALSE(fixture.m_view.GetLog().HasSelection());

    // The rows are gone.
    fixture.Drag(ImVec2(9.0F, 9.0F), ImVec2(700.0F, 280.0F));
    CHECK(fixture.m_view.GetLog().HasSelection());
    fixture.m_view.GetLog().Clear();
    fixture.Frames(2);
    CHECK_FALSE(fixture.m_view.GetLog().HasSelection());
    CHECK(fixture.m_view.GetLog().GetSelectedText().empty());
}

TEST_CASE("Page Up and Page Down scroll the log")
{
    CConsoleFixture fixture;
    for (int i = 0; i < 100; ++i)
    {
        fixture.AddMessage("message " + std::to_string(i));
    }
    fixture.m_view.Open();
    fixture.Frames(SLIDE_FRAMES);
    // The message in the first row.
    const auto FirstShown = [&fixture]
    {
        fixture.Drag(ImVec2(9.0F, 14.0F), ImVec2(700.0F, 14.0F));
        const std::string strText = fixture.m_view.GetLog().GetSelectedText();
        return std::stoi(strText.substr(strText.find(' ')));
    };
    const int iEnd = FirstShown();
    CHECK(iEnd > 50);
    fixture.Press(ImGuiKey_PageUp);
    const int iPageUp = FirstShown();
    CHECK(iPageUp < iEnd - 10);
    // Not moved by a new message.
    fixture.AddMessage("message 100");
    fixture.Frames(2);
    CHECK(FirstShown() == iPageUp);
    for (int i = 0; i < 20; ++i)
    {
        fixture.Press(ImGuiKey_PageUp);
    }
    CHECK(FirstShown() == 0);
    for (int i = 0; i < 20; ++i)
    {
        fixture.Press(ImGuiKey_PageDown);
    }
    CHECK(FirstShown() == iEnd + 1);
}
