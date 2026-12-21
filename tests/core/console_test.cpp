/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    console_test.cpp
 * Purpose: Tests of the developer console: variables of every kind, commands,
 *          the waiting lines and the commands the console brings itself.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "core/console.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using amber::CConsole;
using amber::ConsoleArguments;
using amber::ELogLevel;
using amber::SConsoleHints;

namespace
{

enum class ETerrain
{
    OFF,
    SURFACE,
    GRID,
};

struct SLine
{
    ELogLevel eLevel;
    std::string strText;

    bool operator==(const SLine&) const = default;
};

// A console with one variable of every kind and what it answers.
struct SFixture
{
    std::vector<SLine> vecLines;
    bool bFog = true;
    float flSpeed = 15.0F;
    std::string strName = "Anne";
    ETerrain eTerrain = ETerrain::SURFACE;
    CConsole console{[this](ELogLevel eLevel, std::string_view strText)
                     { vecLines.push_back({eLevel, std::string(strText)}); }};

    SFixture()
    {
        console.AddSwitch("r_fog", "Fog in the distance", bFog);
        console.AddNumber("cl_speed", "Speed of flying", flSpeed, 1.0F, 500.0F);
        console.AddText("name", "Name of the player", strName);
        console.AddChoice("r_terrain", "What of the ground is drawn", eTerrain, {"off", "surface", "grid"});
    }

    // The answer to one line, without the line itself.
    std::vector<SLine> Run(std::string strLine)
    {
        vecLines.clear();
        console.Submit(std::move(strLine));
        console.RunPending();
        REQUIRE_FALSE(vecLines.empty());
        vecLines.erase(vecLines.begin());
        return vecLines;
    }

    // True if the answer is one warning.
    bool IsRefused(std::string strLine)
    {
        const std::vector<SLine> vecAnswer = Run(std::move(strLine));
        return vecAnswer.size() == 1 && vecAnswer[0].eLevel == ELogLevel::LEVEL_WARNING;
    }
};

SLine Info(std::string strText)
{
    return {ELogLevel::LEVEL_INFO, std::move(strText)};
}

bool HasLineWith(const std::vector<SLine>& vecLines, std::string_view strText)
{
    return std::ranges::any_of(vecLines, [strText](const SLine& line)
                               { return line.strText.find(strText) != std::string::npos; });
}

} // namespace

TEST_CASE_FIXTURE(SFixture, "a variable alone shows value, default, what is allowed and help")
{
    bFog = false;
    CHECK(Run("r_fog") == std::vector{Info("r_fog = 0 (default 1; 0 or 1)"), Info("  Fog in the distance")});
    CHECK(Run("cl_speed")[0] == Info("cl_speed = 15 (default 15; a number from 1 to 500)"));
    CHECK(Run("r_terrain")[0] == Info("r_terrain = surface (default surface; off, surface, grid)"));
    CHECK(Run("name")[0] == Info("name = Anne (default Anne)"));
}

TEST_CASE_FIXTURE(SFixture, "a value behind a variable sets the setting itself")
{
    CHECK(Run("r_fog 0") == std::vector{Info("r_fog = 0")});
    CHECK_FALSE(bFog);
    Run("r_fog ON");
    CHECK(bFog);

    CHECK(Run("cl_speed 57.5") == std::vector{Info("cl_speed = 57.5")});
    CHECK(flSpeed == 57.5F);

    CHECK(Run("name \"Dr Hammond\"") == std::vector{Info("name = Dr Hammond")});
    CHECK(strName == "Dr Hammond");
    Run("name \"\"");
    CHECK(strName.empty());

    CHECK(Run("r_terrain GRID") == std::vector{Info("r_terrain = grid")});
    CHECK(eTerrain == ETerrain::GRID);
}

TEST_CASE_FIXTURE(SFixture, "a setting changed elsewhere shows in the console")
{
    flSpeed = 99.0F;
    CHECK(Run("cl_speed")[0].strText.starts_with("cl_speed = 99 "));
}

TEST_CASE_FIXTURE(SFixture, "values that are not allowed change nothing")
{
    CHECK(IsRefused("r_fog 2"));
    CHECK(IsRefused("r_fog \"\""));
    CHECK(bFog);
    for (const char* szValue : {"0.5", "501", "fast", "12x", "57,3", "nan", "inf", "\"\""})
    {
        CAPTURE(szValue);
        CHECK(IsRefused(std::string("cl_speed ") + szValue));
    }
    CHECK(flSpeed == 15.0F);
    CHECK(IsRefused("r_terrain hills"));
    CHECK(eTerrain == ETerrain::SURFACE);
    CHECK(IsRefused("name Dr Hammond"));
    CHECK(strName == "Anne");
}

TEST_CASE_FIXTURE(SFixture, "the limits of a number are allowed")
{
    Run("cl_speed 1");
    CHECK(flSpeed == 1.0F);
    Run("cl_speed 500");
    CHECK(flSpeed == 500.0F);
}

TEST_CASE_FIXTURE(SFixture, "names are found without regard to case")
{
    CHECK(Run("R_FOG 0") == std::vector{Info("r_fog = 0")});
    CHECK(Run("ECHO Hello") == std::vector{Info("Hello")});
}

TEST_CASE_FIXTURE(SFixture, "every line is shown before its answer")
{
    console.Submit("r_fog 0");
    console.Submit("");
    CHECK(vecLines.empty());
    console.RunPending();
    CHECK(vecLines == std::vector{Info("] r_fog 0"), Info("r_fog = 0"), Info("] ")});
    // Every line runs once.
    vecLines.clear();
    console.RunPending();
    CHECK(vecLines.empty());
}

TEST_CASE_FIXTURE(SFixture, "unknown names and open quotation marks are reported")
{
    CHECK(IsRefused("r_frog 1"));
    CHECK(IsRefused("echo \"open"));
    CHECK(IsRefused("help r_frog"));
}

TEST_CASE_FIXTURE(SFixture, "a command gets its arguments if their number is allowed")
{
    std::vector<std::string> vecGot;
    int iRuns = 0;
    console.AddCommand("map <name> [object]", "Opens a level",
                       [&](ConsoleArguments arguments)
                       {
                           vecGot.assign(arguments.begin(), arguments.end());
                           ++iRuns;
                       });
    Run("map as \"big tree\"");
    CHECK(vecGot == std::vector<std::string>{"as", "big tree"});
    CHECK(iRuns == 1);

    const std::vector<SLine> vecAnswer = Run("map");
    REQUIRE(vecAnswer.size() == 3);
    CHECK(vecAnswer[0].eLevel == ELogLevel::LEVEL_WARNING);
    CHECK(vecAnswer[1] == Info("map <name> [object]"));
    CHECK(vecAnswer[2] == Info("  Opens a level"));
    Run("map a b c");
    CHECK(iRuns == 1);
}

TEST_CASE_FIXTURE(SFixture, "the usage of a command limits its arguments")
{
    std::size_t uCount = 99;
    const auto count = [&uCount](ConsoleArguments arguments) { uCount = arguments.size(); };
    console.AddCommand("none", "Takes nothing", count);
    console.AddCommand("some <first> [more...]", "Takes one or more", count);

    Run("none");
    CHECK(uCount == 0);
    uCount = 99;
    Run("none 1");
    Run("some");
    CHECK(uCount == 99);
    Run("some 1");
    CHECK(uCount == 1);
    Run("some 1 2 3 4 5");
    CHECK(uCount == 5);
}

TEST_CASE_FIXTURE(SFixture, "a setting can be read and changed by functions")
{
    // Like V-Sync, which the driver may refuse.
    int iCalls = 0;
    console.AddSwitch("r_vsync", "Waits for the screen",
                      {.defaultValue = true, .get = [] { return false; }, .set = [&iCalls](bool) { ++iCalls; }});
    CHECK(Run("r_vsync 1") == std::vector{Info("r_vsync = 0")});
    CHECK(iCalls == 1);
    CHECK(Run("r_vsync")[0] == Info("r_vsync = 0 (default 1; 0 or 1)"));
}

TEST_CASE_FIXTURE(SFixture, "a value without a word is shown as a number")
{
    eTerrain = static_cast<ETerrain>(7);
    CHECK(Run("r_terrain")[0].strText.starts_with("r_terrain = (value 7) "));
    Run("toggle r_terrain");
    CHECK(eTerrain == ETerrain::OFF);
}

TEST_CASE_FIXTURE(SFixture, "lines a command submits wait for the next call")
{
    console.AddCommand("again", "Submits itself", [this](ConsoleArguments) { console.Submit("again"); });
    CHECK(Run("again").empty());
    vecLines.clear();
    console.RunPending();
    CHECK(vecLines == std::vector{Info("] again")});
}

TEST_CASE_FIXTURE(SFixture, "a name can be taken only once")
{
    bool bOther = false;
    console.AddSwitch("R_Fog", "Another one", bOther);
    console.AddCommand("cl_speed <value>", "Another one", [](ConsoleArguments) {});
    REQUIRE(vecLines.size() == 2);
    CHECK(vecLines[0].eLevel == ELogLevel::LEVEL_ERROR);
    CHECK(vecLines[1].eLevel == ELogLevel::LEVEL_ERROR);
    CHECK(Run("r_fog")[1] == Info("  Fog in the distance"));
    CHECK(Run("cl_speed")[1] == Info("  Speed of flying"));
}

TEST_CASE_FIXTURE(SFixture, "toggle steps through the values and starts again")
{
    CHECK(Run("toggle r_fog") == std::vector{Info("r_fog = 0")});
    Run("toggle r_fog");
    CHECK(bFog);

    Run("toggle r_terrain");
    CHECK(eTerrain == ETerrain::GRID);
    Run("toggle r_terrain");
    CHECK(eTerrain == ETerrain::OFF);

    CHECK(IsRefused("toggle cl_speed"));
    CHECK(IsRefused("toggle r_frog"));
    CHECK(IsRefused("toggle echo"));
}

TEST_CASE_FIXTURE(SFixture, "reset brings back the default")
{
    bFog = false;
    flSpeed = 3.0F;
    strName = "Dr Hammond";
    eTerrain = ETerrain::OFF;
    for (const char* szName : {"r_fog", "cl_speed", "name", "r_terrain"})
    {
        Run(std::string("reset ") + szName);
    }
    CHECK(bFog);
    CHECK(flSpeed == 15.0F);
    CHECK(strName == "Anne");
    CHECK(eTerrain == ETerrain::SURFACE);
    CHECK(IsRefused("reset r_frog"));
}

TEST_CASE_FIXTURE(SFixture, "cvarlist and cmdlist list everything by name")
{
    CHECK(Run("cvarlist") ==
          std::vector{Info("cl_speed = 15 - Speed of flying"), Info("name = Anne - Name of the player"),
                      Info("r_fog = 1 - Fog in the distance"),
                      Info("r_terrain = surface - What of the ground is drawn"), Info("4 variables")});

    const std::vector<SLine> vecCommands = Run("cmdlist");
    REQUIRE(vecCommands.size() == 8);
    CHECK(vecCommands[0].strText.starts_with("cmdlist - "));
    CHECK(vecCommands[3].strText.starts_with("find <text> - "));
    CHECK(vecCommands[7] == Info("7 commands"));
}

TEST_CASE_FIXTURE(SFixture, "find searches names and help")
{
    CHECK(Run("find FOG") == std::vector{Info("r_fog = 1 - Fog in the distance")});
    CHECK(Run("find flying") == std::vector{Info("cl_speed = 15 - Speed of flying")});
    CHECK(Run("find \"a text\"").size() == 2);
    CHECK(Run("find raptor") == std::vector{Info("Nothing found for 'raptor'")});
}

TEST_CASE_FIXTURE(SFixture, "help explains the console, commands and variables")
{
    CHECK(HasLineWith(Run("help"), "cvarlist"));
    CHECK(Run("help toggle") ==
          std::vector{Info("toggle <variable>"), Info("  Switches a variable to its next value")});
    CHECK(Run("help r_fog") == Run("r_fog"));
}

TEST_CASE_FIXTURE(SFixture, "names are suggested once something is typed")
{
    CHECK(console.GetHints("").vecSuggestions.empty());
    CHECK(console.GetHints("x").vecSuggestions.empty());

    const SConsoleHints hints = console.GetHints("  R_");
    CHECK(hints.uWordStart == 2);
    CHECK(hints.uCommon == 2);
    CHECK(hints.vecSuggestions == std::vector<std::string>{"r_fog", "r_terrain"});

    // Commands and variables together, by name.
    CHECK(console.GetHints("c").vecSuggestions == std::vector<std::string>{"cl_speed", "cmdlist", "cvarlist"});
    CHECK(console.GetHints("ec").uCommon == 4);
}

TEST_CASE_FIXTURE(SFixture, "the values of a variable are not suggested")
{
    CHECK(console.GetHints("r_terrain ").vecSuggestions.empty());
    CHECK(console.GetHints("r_terrain g").vecSuggestions.empty());
    CHECK(console.GetHints("cl_speed ").vecSuggestions.empty());
    CHECK(console.GetHints("r_frog ").vecSuggestions.empty());
}

TEST_CASE_FIXTURE(SFixture, "a command suggests its first argument")
{
    console.AddCommand(
        "map <name> [object]", "Opens a level", [](ConsoleArguments) {},
        [] { return std::vector<std::string>{"big tree", "big \xC3\xBC", "Big \xC3\xA4", "lab"}; });
    CHECK(console.GetHints("map ").vecSuggestions.size() == 4);
    CHECK(console.GetHints("map \"big").vecSuggestions.size() == 3);
    CHECK(console.GetHints("map \"big t").vecSuggestions.size() == 1);
    // The two letters begin with the same byte, which alone is no character.
    console.AddCommand(
        "umlaut <letter>", "Has two", [](ConsoleArguments) {},
        [] { return std::vector<std::string>{"a\xC3\xBC", "a\xC3\xA4"}; });
    CHECK(console.GetHints("umlaut ").uCommon == 1);
    CHECK(console.GetHints("umlaut ").uWordStart == 7);
    CHECK(console.GetHints("map lab ").vecSuggestions.empty());

    CHECK(console.GetHints("toggle ").vecSuggestions == std::vector<std::string>{"r_fog", "r_terrain"});
    CHECK(console.GetHints("reset ").vecSuggestions.size() == 4);
    CHECK(console.GetHints("help e").vecSuggestions == std::vector<std::string>{"echo"});
    CHECK(console.GetHints("echo ").vecSuggestions.empty());
}
