/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    scene_details.hpp
 * Purpose: The fields and tables of the blocks of a scene file for the entry
 *          details.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/container.hpp"
#include "toolkit/entry_details.hpp"
#include "toolkit/scene_blocks.hpp"

#include <string>
#include <vector>

namespace amber::toolkit
{

// Adds the content of a block of the scene to content and its lists to
// vecTables. A block that does not fit its kind leaves the reason in strError.
void DescribeSceneBlock(const formats::CContainer& container, const formats::SContainerEntry& entry,
                        const SSceneIndex& index, SEntrySection& content, std::vector<SEntryTable>& vecTables,
                        std::string& strError);

} // namespace amber::toolkit
