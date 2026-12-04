/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    file_names.cpp
 * Purpose: File names from names of the game, see file_names.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "toolkit/file_names.hpp"

#include "formats/text.hpp"

#include <algorithm>
#include <array>
#include <cstddef>

namespace amber::toolkit
{

namespace
{

constexpr std::size_t MAX_LENGTH = 100;
constexpr std::string_view FORBIDDEN = "<>:\"/\\|?*";
constexpr std::array<std::string_view, 4> DEVICES = {"con", "prn", "aux", "nul"};

bool IsDevice(std::string_view strName)
{
    const std::string strStem = formats::ToLower(strName.substr(0, strName.find('.')));
    for (const std::string_view strDevice : DEVICES)
    {
        if (strStem == strDevice)
        {
            return true;
        }
    }
    // COM1 to COM9 and LPT1 to LPT9.
    return strStem.size() == 4 && (strStem.starts_with("com") || strStem.starts_with("lpt")) && strStem[3] >= '1' &&
           strStem[3] <= '9';
}

} // namespace

std::string MakeSafeName(std::string_view strName)
{
    std::string strSafe;
    for (const char c : strName)
    {
        const bool bBad = static_cast<unsigned char>(c) < 0x20 || FORBIDDEN.find(c) != std::string_view::npos;
        strSafe += bBad ? '_' : c;
    }
    const std::size_t uFirst = strSafe.find_first_not_of('.');
    if (uFirst == std::string::npos)
    {
        return {};
    }
    strSafe.erase(0, uFirst);
    if (strSafe.size() > MAX_LENGTH)
    {
        strSafe.resize(MAX_LENGTH);
    }
    strSafe.erase(strSafe.find_last_not_of(". ") + 1);
    return IsDevice(strSafe) ? "_" + strSafe : strSafe;
}

std::string MakeReferenceName(std::string_view strName)
{
    std::string strSafe = MakeSafeName(strName);
    std::replace(strSafe.begin(), strSafe.end(), ' ', '_');
    return strSafe;
}

std::string TextureFileBase(std::string_view strTextureName)
{
    const std::size_t uSeparator = strTextureName.find_last_of("/\\");
    std::string_view strFile =
        uSeparator == std::string_view::npos ? strTextureName : strTextureName.substr(uSeparator + 1);
    const std::size_t uDot = strFile.find_last_of('.');
    if (uDot != std::string_view::npos && uDot > 0)
    {
        strFile = strFile.substr(0, uDot);
    }
    return MakeReferenceName(strFile);
}

bool CUniqueNames::TryClaim(const std::string& strName)
{
    return m_used.insert(formats::ToLower(strName)).second;
}

std::string CUniqueNames::Claim(const std::string& strBase)
{
    std::string strName = strBase;
    for (unsigned uCount = 2; !TryClaim(strName); ++uCount)
    {
        strName = strBase + "_" + std::to_string(uCount);
    }
    return strName;
}

} // namespace amber::toolkit
