/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    placement_details.hpp
 * Purpose: One placement of a level as labelled text and tables for the
 *          properties of the explorer: where it stands, what it shows and its
 *          property set as an indented tree of values.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/container.hpp"
#include "toolkit/entry_details.hpp"
#include "toolkit/level_structure.hpp"
#include "toolkit/level_triggers.hpp"

#include <cstddef>
#include <cstdint>

namespace amber::toolkit
{

// "Placement" with name, class, object, position, rotation, scale and the
// property set, whose values follow as a table in tree order. level gives the
// names of the blocks. With pTriggers, a trigger gets the section "Trigger"
// with what fires it, its actions, the placements and the sounds it names,
// and a placement that triggers name gets "Triggered by".
SEntryDetails DescribePlacement(const formats::CContainer& level, const SLevelStructure& structure,
                                std::size_t uPlacement, const SLevelTriggers* pTriggers = nullptr);

// Adds the section "Played by" with the triggers of the level that name the
// sound uSoundId, linked; nothing if none does.
void AddSoundTriggers(const SLevelStructure& structure, const SLevelTriggers& triggers, std::uint32_t uSoundId,
                      SEntryDetails& details);

} // namespace amber::toolkit
