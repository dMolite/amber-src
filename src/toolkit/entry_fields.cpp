/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    entry_fields.cpp
 * Purpose: Building blocks of the entry details, see entry_fields.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "toolkit/entry_fields.hpp"

#include "formats/container.hpp"

#include <format>
#include <utility>

namespace amber::toolkit::fields
{

namespace
{

// "80000003 geometry" and the name, if the key has one.
std::string DescribeTarget(const formats::CContainer& container, const formats::SContainerEntry& entry)
{
    std::string strText = Hex(entry.uId) + " " + TypeName(entry.uType);
    if (const std::string* pName = container.FindName(entry.uKey); pName != nullptr && !pName->empty())
    {
        strText += " ";
        strText += *pName;
    }
    return strText;
}

} // namespace

std::string Hex(std::uint32_t uValue)
{
    return std::format("{:08X}", uValue);
}

std::string TypeName(std::uint32_t uType)
{
    const char* szType = formats::BlockTypeName(uType);
    return szType != nullptr ? szType : Hex(uType);
}

SEntryField Reference(const formats::CContainer& container, std::string strLabel, std::uint32_t uId)
{
    if (uId == 0)
    {
        return {std::move(strLabel), "none", std::nullopt};
    }
    if (const formats::SContainerEntry* pTarget = container.FindById(uId))
    {
        return {std::move(strLabel), DescribeTarget(container, *pTarget), uId};
    }
    return {std::move(strLabel), Hex(uId) + " (not in the file)", std::nullopt};
}

SEntryField Number(std::string strLabel, std::size_t uValue)
{
    return {std::move(strLabel), std::to_string(uValue), std::nullopt};
}

std::string Float(float flValue)
{
    return std::format("{}", flValue);
}

SEntryTable* AddTable(std::vector<SEntryTable>& vecTables, std::string strTitle,
                      std::initializer_list<const char*> columns, std::size_t uRows)
{
    if (uRows == 0)
    {
        return nullptr;
    }
    SEntryTable& table = vecTables.emplace_back();
    table.strTitle = std::move(strTitle);
    table.vecColumns.assign(columns.begin(), columns.end());
    table.vecCells.reserve(table.vecColumns.size() * uRows);
    return &table;
}

std::string VectorText(const SVector3& vector)
{
    return Float(vector.flX) + ", " + Float(vector.flY) + ", " + Float(vector.flZ);
}

void AddCells(std::vector<std::string>& vecCells, const SVector3& vector)
{
    vecCells.push_back(Float(vector.flX));
    vecCells.push_back(Float(vector.flY));
    vecCells.push_back(Float(vector.flZ));
}

} // namespace amber::toolkit::fields
