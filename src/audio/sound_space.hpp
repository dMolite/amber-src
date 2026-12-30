/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    sound_space.hpp
 * Purpose: How the sounds in space are played, from CAudioDevice for
 *          CSoundSource.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <cstdint>

namespace amber
{

struct SSoundSpace
{
    // See CAudioDevice::SetOriginalPanning.
    bool bOriginalPanning = false;
    // See CReverb::GetSlot.
    std::uint32_t uReverbSlot = 0;
    // See SReverb::flDecay.
    float flReverbDecay = 0.0F;
};

} // namespace amber
