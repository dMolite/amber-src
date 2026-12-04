/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    file_names_test.cpp
 * Purpose: Tests of the file names the tools write and of ToLower.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "toolkit/file_names.hpp"
#include "toolkit/text.hpp"

#include <doctest/doctest.h>

#include <string>

using amber::toolkit::MakeSafeName;
using amber::toolkit::TextureFileBase;

TEST_CASE("ToLower changes only ASCII letters")
{
    CHECK(amber::toolkit::ToLower("AbC-9_Ä") == "abc-9_Ä");
}

TEST_CASE("safe names replace what Windows forbids")
{
    CHECK(MakeSafeName("Rock01") == "Rock01");
    CHECK(MakeSafeName("a<b>c:d\"e/f\\g|h?i*j") == "a_b_c_d_e_f_g_h_i_j");
    CHECK(MakeSafeName("tab\there") == "tab_here");
    CHECK(MakeSafeName("..hidden") == "hidden");
    CHECK(MakeSafeName("trailing. .") == "trailing");
    CHECK(MakeSafeName("...") == "");
    CHECK(MakeSafeName(std::string(150, 'x')).size() == 100);
}

TEST_CASE("safe names do not hit device names")
{
    CHECK(MakeSafeName("CON") == "_CON");
    CHECK(MakeSafeName("nul.txt") == "_nul.txt");
    CHECK(MakeSafeName("com1") == "_com1");
    CHECK(MakeSafeName("LPT9") == "_LPT9");
    CHECK(MakeSafeName("com0") == "com0");
    CHECK(MakeSafeName("console") == "console");
}

TEST_CASE("reference names have no spaces")
{
    CHECK(MakeSafeName("$FVGiant Felled Tree00-00") == "$FVGiant Felled Tree00-00");
    CHECK(amber::toolkit::MakeReferenceName("$FVGiant Felled Tree00-00") == "$FVGiant_Felled_Tree00-00");
    CHECK(amber::toolkit::MakeReferenceName("TrnObj_ Dirt01-00 ") == "TrnObj__Dirt01-00");
    CHECK(amber::toolkit::MakeReferenceName("a:b") == "a_b");
}

TEST_CASE("texture file base is the picture name without folder and ending")
{
    CHECK(TextureFileBase("Map\\it\\Old Door.bmp") == "Old_Door");
    CHECK(TextureFileBase("Map\\as\\AAlberto01b8.bmp") == "AAlberto01b8");
    CHECK(TextureFileBase("Map/be/Rock.bmp") == "Rock");
    CHECK(TextureFileBase("NoEnding") == "NoEnding");
    CHECK(TextureFileBase(".bmp") == "bmp");
}

TEST_CASE("unique names count up and ignore the case")
{
    amber::toolkit::CUniqueNames names;
    CHECK(names.Claim("Door") == "Door");
    CHECK(names.Claim("door") == "door_2");
    CHECK(names.Claim("DOOR") == "DOOR_3");
    CHECK_FALSE(names.TryClaim("door_2"));
    CHECK(names.TryClaim("Window"));
}
