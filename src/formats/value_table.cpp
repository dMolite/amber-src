/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    value_table.cpp
 * Purpose: Parsing and validation of value tables.
 * Source:  Format derived from our own analysis, see docs/formats/valuetable.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/value_table.hpp"

#include "formats/binary_read.hpp"

#include <algorithm>
#include <bit>
#include <utility>

namespace amber::formats
{

namespace
{

// The two lists start with their count, written twice with zeros around it.
constexpr std::size_t STRING_HEAD_ZEROS = 6;
constexpr std::size_t VALUE_HEAD_ZEROS = 5;
// Smallest records: an empty text with two integers, and a truth value.
constexpr std::size_t MIN_STRING_SIZE = 9;
constexpr std::size_t MIN_VALUE_SIZE = 36;
constexpr std::size_t VALUE_ZEROS = 8;
constexpr std::size_t MEMBER_SIZE = 8;

// Type codes of the value records.
constexpr std::uint8_t TYPE_BOOLEAN = 1;
constexpr std::uint8_t TYPE_INTEGER = 3;
constexpr std::uint8_t TYPE_FLOAT = 4;
constexpr std::uint8_t TYPE_TEXT = 5;
constexpr std::uint8_t TYPE_GROUP = 6;

// Walks through the data. Every function returns false instead of reading
// beyond the end.
class CReader
{
public:
    explicit CReader(std::span<const std::uint8_t> data) : m_data(data)
    {
    }

    std::size_t GetRemaining() const
    {
        return m_data.size() - m_uPos;
    }

    bool ReadByte(std::uint8_t& uValue)
    {
        if (GetRemaining() < 1)
        {
            return false;
        }
        uValue = m_data[m_uPos++];
        return true;
    }

    bool Read(std::uint32_t& uValue)
    {
        if (GetRemaining() < 4)
        {
            return false;
        }
        uValue = ReadU32(m_data, m_uPos);
        m_uPos += 4;
        return true;
    }

    // Reads a value that has to be uExpected.
    bool Expect(std::uint32_t uExpected)
    {
        std::uint32_t uValue = 0;
        return Read(uValue) && uValue == uExpected;
    }

    bool ExpectZeros(std::size_t uCount)
    {
        if (GetRemaining() < uCount)
        {
            return false;
        }
        const auto zeros = m_data.subspan(m_uPos, uCount);
        m_uPos += uCount;
        return std::all_of(zeros.begin(), zeros.end(), [](std::uint8_t uByte) { return uByte == 0; });
    }

    // A zero terminated text.
    bool ReadText(std::string& strText)
    {
        const auto rest = m_data.subspan(m_uPos);
        const auto end = std::find(rest.begin(), rest.end(), std::uint8_t{0});
        if (end == rest.end())
        {
            return false;
        }
        strText.assign(rest.begin(), end);
        m_uPos += strText.size() + 1;
        return true;
    }

    // Reads the head of a list and checks that the count can fit into the data.
    bool ReadListHead(std::size_t uZeros, std::size_t uMinRecordSize, std::uint32_t& uCount)
    {
        return ExpectZeros(uZeros) && Read(uCount) && ExpectZeros(uZeros) && Expect(uCount) &&
               uCount <= GetRemaining() / uMinRecordSize;
    }

private:
    std::span<const std::uint8_t> m_data;
    std::size_t m_uPos = 0;
};

// Reads the data of a value. Returns nullptr on success, else the reason.
const char* ReadContent(CReader& reader, std::uint8_t uType, std::vector<bool>& vecIsMember, std::uint32_t uNumber,
                        SValue& value)
{
    switch (uType)
    {
        case TYPE_BOOLEAN:
        {
            std::uint8_t uValue = 0;
            if (!reader.ReadByte(uValue) || uValue > 1)
            {
                return "value table has a damaged truth value";
            }
            value.content = uValue == 1;
            return nullptr;
        }
        case TYPE_INTEGER:
        case TYPE_FLOAT:
        {
            std::uint32_t uValue = 0;
            if (!reader.Read(uValue))
            {
                return "value table ends inside a value";
            }
            if (uType == TYPE_INTEGER)
            {
                value.content = static_cast<std::int32_t>(uValue);
            }
            else
            {
                value.content = std::bit_cast<float>(uValue);
            }
            return nullptr;
        }
        case TYPE_TEXT:
        {
            std::string strText;
            if (!reader.ReadText(strText))
            {
                return "value table ends inside a value";
            }
            value.content = std::move(strText);
            return nullptr;
        }
        case TYPE_GROUP:
        {
            std::uint32_t uCount = 0;
            if (!reader.Read(uCount) || uCount > reader.GetRemaining() / MEMBER_SIZE)
            {
                return "value table ends inside a value";
            }
            ValueGroup group(uCount);
            for (std::uint32_t& uMember : group)
            {
                if (!reader.Read(uMember) || !reader.Expect(1))
                {
                    return "value table has a damaged group";
                }
                // Only earlier values, each in one group, keeps the groups a tree.
                if (uMember >= uNumber || vecIsMember[uMember])
                {
                    return "value table has an invalid group member";
                }
                vecIsMember[uMember] = true;
            }
            value.content = std::move(group);
            return nullptr;
        }
        default:
            return "value table has an unknown type";
    }
}

} // namespace

std::optional<SValueTable> ParseValueTable(std::span<const std::uint8_t> data, std::string& strError)
{
    const auto Fail = [&strError](const char* szReason)
    {
        strError = szReason;
        return std::nullopt;
    };

    CReader reader(data);
    SValueTable table;

    std::uint32_t uStringCount = 0;
    if (!reader.ReadListHead(STRING_HEAD_ZEROS, MIN_STRING_SIZE, uStringCount))
    {
        return Fail("value table has a damaged string list head");
    }
    table.vecStrings.resize(uStringCount);
    for (std::uint32_t i = 0; i < uStringCount; ++i)
    {
        STableString& entry = table.vecStrings[i];
        if (!reader.ReadText(entry.strText) || !reader.Expect(i) || !reader.Read(entry.uUseCount))
        {
            return Fail("value table has a damaged string");
        }
    }

    std::uint32_t uValueCount = 0;
    if (!reader.ReadListHead(VALUE_HEAD_ZEROS, MIN_VALUE_SIZE, uValueCount))
    {
        return Fail("value table has a damaged value list head");
    }
    table.vecValues.resize(uValueCount);
    std::vector<bool> vecIsMember(uValueCount);
    for (std::uint32_t i = 0; i < uValueCount; ++i)
    {
        SValue& value = table.vecValues[i];
        std::uint8_t uType = 0;
        std::uint8_t uFirst = 0;
        std::uint8_t uSecond = 0;
        const bool bHead = reader.ReadByte(uType) && reader.ReadByte(uFirst) && reader.ReadByte(uSecond) &&
                           uFirst == 1 && uSecond == 0 && reader.Expect(i) && reader.Expect(1) &&
                           reader.Read(value.uName) && reader.Read(value.uUnknown) && reader.ExpectZeros(VALUE_ZEROS);
        if (!bHead)
        {
            return Fail("value table has a damaged value head");
        }
        if (value.uName >= uStringCount)
        {
            return Fail("value table refers to a missing string");
        }
        if (const char* szReason = ReadContent(reader, uType, vecIsMember, i, value))
        {
            return Fail(szReason);
        }
        if (!reader.Expect(i) || !reader.Expect(1))
        {
            return Fail("value table has a damaged value end");
        }
    }
    if (reader.GetRemaining() != 0)
    {
        return Fail("value table has data behind its last value");
    }
    return table;
}

const SValue* FindMember(const SValueTable& table, std::uint32_t uGroup, std::string_view strName)
{
    if (uGroup >= table.vecValues.size())
    {
        return nullptr;
    }
    const auto* pGroup = std::get_if<ValueGroup>(&table.vecValues[uGroup].content);
    if (pGroup == nullptr)
    {
        return nullptr;
    }
    for (const std::uint32_t uMember : *pGroup)
    {
        const SValue& value = table.vecValues[uMember];
        if (table.vecStrings[value.uName].strText == strName)
        {
            return &value;
        }
    }
    return nullptr;
}

} // namespace amber::formats
