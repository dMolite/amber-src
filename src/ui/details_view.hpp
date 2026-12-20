/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    details_view.hpp
 * Purpose: Draws the details of an entry, a placement or a texture with Dear
 *          ImGui: sections of fields, lists that open below their field, links
 *          and copying of values and cells. Used by the Properties panel of
 *          the explorer and the debug overlay of the engine.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "toolkit/entry_details.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

namespace amber::ui
{

// The link the user clicked in the details.
struct SDetailsLink
{
    // Block ID of an entry.
    std::optional<std::uint32_t> entry{};
    // Texture ID of a texture.
    std::optional<std::uint32_t> texture{};
    // Position of a placement in the level structure.
    std::optional<std::size_t> placement{};
    // ID of a sound in the sound archive.
    std::optional<std::uint32_t> sound{};
};

// Which links the viewer can follow; the others are plain text.
enum class ELinks
{
    // Placements only, for a viewer of a level without its entries.
    PLACEMENTS,
    ALL,
};

// A cell of one of the lists of the details.
struct SMarkedCell
{
    std::size_t uTable = 0;
    std::size_t uRow = 0;
    std::size_t uColumn = 0;

    bool operator==(const SMarkedCell&) const = default;
};

class CDetailsView
{
public:
    // Forgets the marked cell; call when other details are shown.
    void Reset();

    // Draws details into the current window. activeLine is the subtitle line
    // to mark while its sound plays. eLinks tells which links can be
    // clicked; the others are plain text. Returns the link clicked.
    SDetailsLink Draw(const toolkit::SEntryDetails& details, std::optional<std::size_t> activeLine = std::nullopt,
                      ELinks eLinks = ELinks::ALL);

private:
    // Ctrl+C in the window copies the marked cell.
    void CopyMarkedCell(const toolkit::SEntryDetails& details) const;

    // The cell of a list that the user marked, which Ctrl+C copies.
    std::optional<SMarkedCell> m_marked;
};

} // namespace amber::ui
