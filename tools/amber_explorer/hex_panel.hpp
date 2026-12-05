/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    hex_panel.hpp
 * Purpose: The Hex panel of the explorer: the bytes of the selected entry as a
 *          hex dump (offset, 16 bytes in hexadecimal, the same bytes as text),
 *          and copying the whole dump.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/container.hpp"

#include <imgui.h>

#include <cstddef>
#include <optional>

namespace amber::explorer
{

class CHexPanel
{
public:
    // Font with one width for every character; nullptr keeps the current font.
    void SetFont(ImFont* pFont)
    {
        m_pFont = pFont;
    }

    // Draws the panel as window szName; pOpen is cleared by its close button.
    // selected is the position of the entry in the directory of pContainer.
    void Draw(const char* szName, bool* pOpen, const formats::CContainer* pContainer,
              std::optional<std::size_t> selected);

private:
    void DrawEntry(const formats::CContainer& container, std::size_t uSelected);

    ImFont* m_pFont = nullptr;
    // The entry shown last, to start at the top and log when it changes.
    const formats::CContainer* m_pShownContainer = nullptr;
    std::optional<std::size_t> m_shown;
};

} // namespace amber::explorer
