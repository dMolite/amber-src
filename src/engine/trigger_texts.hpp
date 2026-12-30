/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    trigger_texts.hpp
 * Purpose: The texts that triggers show on the screen, one after the other.
 * Source:  Our own tests of the game, see docs/formats/triggers.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "toolkit/level_structure.hpp"
#include "toolkit/level_triggers.hpp"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <vector>

namespace amber
{

// When a trigger fires is not decided here, see CLevelTriggers.
class CTriggerTexts
{
public:
    // Shows the texts of the trigger at uPlacement of structure, which fired
    // uFiredBefore times before. A text waits until those of other triggers have
    // had their time.
    void Fire(const toolkit::SLevelStructure& structure, const toolkit::SLevelTriggers& triggers,
              std::size_t uPlacement, std::uint32_t uFiredBefore);

    // To be called once per frame.
    void Update(double dSeconds);

    // In UTF-8, empty for none.
    const std::string& GetText() const
    {
        return m_strShown;
    }

    void Clear();

private:
    struct SLaterText
    {
        std::string strText;
        double dWait = 0.0;
    };

    // Whose time has not come yet, by the waits of their triggers.
    std::vector<SLaterText> m_vecLater;
    // Whose time has come.
    std::deque<std::string> m_queue;
    std::string m_strShown;
    // For the text shown.
    double m_dSecondsLeft = 0.0;
};

} // namespace amber
