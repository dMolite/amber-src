/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    openal.cpp
 * Purpose: Errors of OpenAL as text, see openal.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "audio/openal.hpp"

#include "core/log.hpp"

#include <format>

namespace amber
{

std::string DescribeAlcError(ALCdevice* pDevice)
{
    const ALCenum eError = alcGetError(pDevice);
    const ALCchar* szText = alcGetString(pDevice, eError);
    return std::format("{} (0x{:X})", szText == nullptr ? "unknown error" : szText, eError);
}

bool LogAlError(const char* szAction)
{
    const ALenum eError = alGetError();
    if (eError == AL_NO_ERROR)
    {
        return true;
    }
    const ALchar* szText = alGetString(eError);
    LogError("Cannot {}: {} (0x{:X})", szAction, szText == nullptr ? "unknown error" : szText, eError);
    return false;
}

} // namespace amber
