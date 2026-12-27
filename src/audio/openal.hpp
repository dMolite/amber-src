/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    openal.hpp
 * Purpose: The headers of OpenAL with the functions of the extensions, and its
 *          errors as text. Only for the source files of src/audio.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

// Declares the functions of the extensions. OpenAL Soft exports only the older
// ones; the others come from alcGetProcAddress.
#define AL_ALEXT_PROTOTYPES
#include <AL/al.h>
#include <AL/alc.h>
#include <AL/alext.h>

#include <string>

// The extension AL_SOFTX_source_panning of OpenAL Soft is still in progress, so
// its headers do not have it. Only to be used if it is present.
#ifndef AL_PANNING_ENABLED_SOFT
#define AL_PANNING_ENABLED_SOFT 0x19EC
#define AL_PAN_SOFT 0x19ED
#endif

namespace amber
{

// The last error of pDevice, or of opening a device for nullptr. Clears it.
std::string DescribeAlcError(ALCdevice* pDevice);

// Logs the last error of the context, if there is one, as "Cannot <szAction>:"
// and clears it. Returns whether there was none.
bool LogAlError(const char* szAction);

} // namespace amber
