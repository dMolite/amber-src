/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    file_names.hpp
 * Purpose: Turns names of the game into file names that work on Windows and
 *          Linux, and keeps them apart when several would be the same.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <string>
#include <string_view>
#include <unordered_set>

namespace amber::toolkit
{

// Characters that are not allowed become '_', leading dots are dropped (no
// hidden files), trailing dots and spaces are dropped, the length is limited to
// 100 bytes and names of Windows devices such as CON get a leading '_'. May
// return an empty text.
std::string MakeSafeName(std::string_view strName);

// Like MakeSafeName, and spaces become '_' as well. For files that other files
// name: OBJ and MTL separate the names in a line by spaces.
std::string MakeReferenceName(std::string_view strName);

// The picture name of a texture as a file name without ending, without spaces
// like MakeReferenceName: "Map\as\AAlberto01b8.bmp" becomes "AAlberto01b8".
std::string TextureFileBase(std::string_view strTextureName);

// Remembers the file names given out, compared without case as Windows does.
class CUniqueNames
{
public:
    // Takes the name if it is still free. Returns false if it is taken.
    bool TryClaim(const std::string& strName);

    // Returns strBase if it is free, else strBase_2, strBase_3 and so on.
    std::string Claim(const std::string& strBase);

private:
    std::unordered_set<std::string> m_used;
};

} // namespace amber::toolkit
