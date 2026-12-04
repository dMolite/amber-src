/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    main.cpp
 * Purpose: Entry point of the Amber Explorer, the graphical tool to look into
 *          the files of the game. So far it only proves that Dear ImGui is
 *          built and linked; the window follows.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include <imgui.h>

#include <cstdio>

int main()
{
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    std::printf("Amber Explorer, Dear ImGui %s\n", ImGui::GetVersion());
    ImGui::DestroyContext();
    return 0;
}
