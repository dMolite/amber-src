/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    properties_panel.hpp
 * Purpose: The Properties panel of the explorer: what the parsers read from
 *          the selected entry, and the blocks it refers to and that refer to
 *          it, as links that select the other block.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/container.hpp"
#include "toolkit/entry_details.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

namespace amber::explorer
{

class CPropertiesPanel
{
public:
    // pContainer must stay valid until the next call; nullptr when no file is
    // open. Builds the index of the references once per file.
    void SetContainer(const formats::CContainer* pContainer);

    // Draws the panel as window szName for the entry at position selected in
    // the directory. Returns the block ID of a link the user clicked.
    std::optional<std::uint32_t> Draw(const char* szName, bool* pOpen, std::optional<std::size_t> selected);

private:
    std::optional<std::uint32_t> DrawDetails();

    const formats::CContainer* m_pContainer = nullptr;
    std::optional<toolkit::CReferenceIndex> m_references;
    // The details of the entry at m_shown, read when the selection changes.
    std::optional<std::size_t> m_shown;
    toolkit::SEntryDetails m_details;
};

} // namespace amber::explorer
