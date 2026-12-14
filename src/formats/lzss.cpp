/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    lzss.cpp
 * Purpose: LZSS compression and decompression with a 4 KiB window.
 * Source:  General knowledge of the method, see lzss.hpp
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/lzss.hpp"

#include <algorithm>
#include <array>
#include <cstddef>

namespace amber::formats
{

namespace
{

constexpr std::size_t WINDOW_SIZE = 4096;
constexpr std::size_t WINDOW_MASK = WINDOW_SIZE - 1;
constexpr std::size_t MIN_MATCH = 3;
// The length is stored in 4 bits on top of the minimum.
constexpr std::size_t MAX_MATCH = MIN_MATCH + 15;
// Bytes unpacked between two reports of the progress.
constexpr std::size_t PROGRESS_STEP = std::size_t{256} * 1024;

// Finds the longest earlier occurrence of the string at a window position. The
// strings of the window hang in one binary tree per first byte, ordered by
// their content. Which of several equal matches is found depends on that tree,
// so it has to be built exactly like the original packer builds it.
class CMatchTree
{
public:
    CMatchTree(std::size_t uMaxMatch, std::uint8_t uFill)
        : m_uMaxMatch(uMaxMatch), m_vecBuffer(WINDOW_SIZE + uMaxMatch - 1, uFill), m_vecLeft(NIL_SLOTS, NIL),
          m_vecRight(NIL_SLOTS, NIL), m_vecParent(NIL_SLOTS, NIL)
    {
    }

    // Writes a byte of the window. The start is repeated behind the window, so
    // that comparisons need no wrap-around.
    void SetByte(std::size_t uPos, std::uint8_t uByte)
    {
        m_vecBuffer[uPos] = uByte;
        if (uPos < m_uMaxMatch - 1)
        {
            m_vecBuffer[uPos + WINDOW_SIZE] = uByte;
        }
    }

    std::uint8_t GetByte(std::size_t uPos) const
    {
        return m_vecBuffer[uPos];
    }

    // Result of the last Insert.
    std::size_t GetMatchLength() const
    {
        return m_uMatchLength;
    }

    std::size_t GetMatchPosition() const
    {
        return m_uMatchPosition;
    }

    // Adds the string at uPos and searches the longest match on the way.
    void Insert(std::size_t uPos)
    {
        int iCompare = 1;
        const std::uint8_t* pKey = &m_vecBuffer[uPos];
        std::size_t uNode = WINDOW_SIZE + 1 + pKey[0];
        m_vecRight[uPos] = NIL;
        m_vecLeft[uPos] = NIL;
        m_uMatchLength = 0;
        for (;;)
        {
            std::vector<std::size_t>& vecChild = iCompare >= 0 ? m_vecRight : m_vecLeft;
            if (vecChild[uNode] == NIL)
            {
                vecChild[uNode] = uPos;
                m_vecParent[uPos] = uNode;
                return;
            }
            uNode = vecChild[uNode];

            std::size_t i = 1;
            for (; i < m_uMaxMatch; ++i)
            {
                iCompare = static_cast<int>(pKey[i]) - static_cast<int>(m_vecBuffer[uNode + i]);
                if (iCompare != 0)
                {
                    break;
                }
            }
            if (i > m_uMatchLength)
            {
                m_uMatchPosition = uNode;
                m_uMatchLength = i;
                if (i >= m_uMaxMatch)
                {
                    break;
                }
            }
        }

        // The string equals an older one completely: the new one takes its place.
        m_vecParent[uPos] = m_vecParent[uNode];
        m_vecLeft[uPos] = m_vecLeft[uNode];
        m_vecRight[uPos] = m_vecRight[uNode];
        m_vecParent[m_vecLeft[uNode]] = uPos;
        m_vecParent[m_vecRight[uNode]] = uPos;
        std::vector<std::size_t>& vecSlot = m_vecRight[m_vecParent[uNode]] == uNode ? m_vecRight : m_vecLeft;
        vecSlot[m_vecParent[uNode]] = uPos;
        m_vecParent[uNode] = NIL;
    }

    // Removes the string at uPos, if it is in the tree.
    void Remove(std::size_t uPos)
    {
        if (m_vecParent[uPos] == NIL)
        {
            return;
        }
        std::size_t uReplacement = NIL;
        if (m_vecRight[uPos] == NIL)
        {
            uReplacement = m_vecLeft[uPos];
        }
        else if (m_vecLeft[uPos] == NIL)
        {
            uReplacement = m_vecRight[uPos];
        }
        else
        {
            uReplacement = m_vecLeft[uPos];
            if (m_vecRight[uReplacement] != NIL)
            {
                do
                {
                    uReplacement = m_vecRight[uReplacement];
                } while (m_vecRight[uReplacement] != NIL);
                m_vecRight[m_vecParent[uReplacement]] = m_vecLeft[uReplacement];
                m_vecParent[m_vecLeft[uReplacement]] = m_vecParent[uReplacement];
                m_vecLeft[uReplacement] = m_vecLeft[uPos];
                m_vecParent[m_vecLeft[uPos]] = uReplacement;
            }
            m_vecRight[uReplacement] = m_vecRight[uPos];
            m_vecParent[m_vecRight[uPos]] = uReplacement;
        }
        m_vecParent[uReplacement] = m_vecParent[uPos];
        std::vector<std::size_t>& vecSlot = m_vecRight[m_vecParent[uPos]] == uPos ? m_vecRight : m_vecLeft;
        vecSlot[m_vecParent[uPos]] = uReplacement;
        m_vecParent[uPos] = NIL;
    }

private:
    // "No node". The slots behind the window are the roots of the 256 trees.
    static constexpr std::size_t NIL = WINDOW_SIZE;
    static constexpr std::size_t NIL_SLOTS = WINDOW_SIZE + 257;

    std::size_t m_uMaxMatch;
    std::size_t m_uMatchLength = 0;
    std::size_t m_uMatchPosition = 0;
    std::vector<std::uint8_t> m_vecBuffer;
    std::vector<std::size_t> m_vecLeft;
    std::vector<std::size_t> m_vecRight;
    std::vector<std::size_t> m_vecParent;
};

} // namespace

std::optional<std::vector<std::uint8_t>> UnpackLzss(std::span<const std::uint8_t> stream, std::size_t uExpected,
                                                    SLzssWindow windowSetup, CProgress* pProgress)
{
    std::array<std::uint8_t, WINDOW_SIZE> window{};
    window.fill(windowSetup.uFill);
    std::size_t uWindowPos = windowSetup.uStart & WINDOW_MASK;

    std::vector<std::uint8_t> vecOutput;
    vecOutput.reserve(uExpected);
    const auto Emit = [&](std::uint8_t uByte)
    {
        vecOutput.push_back(uByte);
        window[uWindowPos] = uByte;
        uWindowPos = (uWindowPos + 1) & WINDOW_MASK;
    };

    SetTotal(pProgress, uExpected);
    std::size_t uPos = 0;
    std::size_t uNextReport = PROGRESS_STEP;
    while (vecOutput.size() < uExpected && uPos < stream.size())
    {
        if (pProgress != nullptr && vecOutput.size() >= uNextReport)
        {
            pProgress->SetDone(vecOutput.size());
            if (pProgress->IsCanceled())
            {
                return std::nullopt;
            }
            uNextReport = vecOutput.size() + PROGRESS_STEP;
        }
        // One flag byte describes the next 8 items, lowest bit first.
        const unsigned uFlags = stream[uPos++];
        for (unsigned uBit = 0; uBit < 8 && vecOutput.size() < uExpected && uPos < stream.size(); ++uBit)
        {
            if ((uFlags >> uBit & 1U) != 0)
            {
                Emit(stream[uPos++]);
                continue;
            }

            if (uPos + 1 >= stream.size())
            {
                uPos = stream.size();
                break;
            }
            // Two bytes: 12 bit window position and 4 bit length.
            const std::size_t uLow = stream[uPos++];
            const std::size_t uHigh = stream[uPos++];
            const std::size_t uStart = uLow | (uHigh & 0xF0U) << 4U;
            const std::size_t uLength = (uHigh & 0x0FU) + MIN_MATCH;
            // Byte by byte, because a match may read what it has just written.
            for (std::size_t i = 0; i < uLength && vecOutput.size() < uExpected; ++i)
            {
                Emit(window[(uStart + i) & WINDOW_MASK]);
            }
        }
    }

    if (vecOutput.size() != uExpected)
    {
        return std::nullopt;
    }
    SetDone(pProgress, vecOutput.size());
    return vecOutput;
}

std::optional<std::vector<std::uint8_t>> PackLzss(std::span<const std::uint8_t> data, SLzssWindow windowSetup)
{
    const std::size_t uStart = windowSetup.uStart & WINDOW_MASK;
    const std::size_t uMaxMatch = WINDOW_SIZE - uStart;
    if (uMaxMatch < MIN_MATCH || uMaxMatch > MAX_MATCH)
    {
        return std::nullopt;
    }
    std::vector<std::uint8_t> vecOutput;
    if (data.empty())
    {
        return vecOutput;
    }

    CMatchTree tree(uMaxMatch, windowSetup.uFill);
    // The look-ahead sits at the start position, the oldest byte right behind it.
    std::size_t uCurrent = uStart;
    std::size_t uOldest = 0;
    std::size_t uRead = 0;
    std::size_t uLookAhead = 0;
    for (; uLookAhead < uMaxMatch && uRead < data.size(); ++uLookAhead)
    {
        tree.SetByte(uStart + uLookAhead, data[uRead++]);
    }
    // The window before the start holds the fill, make it known to the tree.
    for (std::size_t i = 1; i <= uMaxMatch; ++i)
    {
        tree.Insert(uCurrent - i);
    }
    tree.Insert(uCurrent);

    // Up to 8 items follow their flag byte, a literal takes 1 byte, a match 2.
    std::array<std::uint8_t, 16> items{};
    std::size_t uItemBytes = 0;
    unsigned uFlags = 0;
    unsigned uMask = 1;
    const auto Flush = [&]()
    {
        vecOutput.push_back(static_cast<std::uint8_t>(uFlags));
        vecOutput.insert(vecOutput.end(), items.begin(), items.begin() + static_cast<std::ptrdiff_t>(uItemBytes));
        uFlags = 0;
        uMask = 1;
        uItemBytes = 0;
    };

    do
    {
        std::size_t uMatch = std::min(tree.GetMatchLength(), uLookAhead);
        if (uMatch < MIN_MATCH)
        {
            uMatch = 1;
            uFlags |= uMask;
            items[uItemBytes++] = tree.GetByte(uCurrent);
        }
        else
        {
            const std::size_t uPosition = tree.GetMatchPosition();
            items[uItemBytes++] = static_cast<std::uint8_t>(uPosition);
            items[uItemBytes++] = static_cast<std::uint8_t>((uPosition >> 4U & 0xF0U) | (uMatch - MIN_MATCH));
        }
        uMask <<= 1U;
        if (uMask == 0x100U)
        {
            Flush();
        }

        // Move the window over the bytes just coded.
        std::size_t i = 0;
        for (; i < uMatch && uRead < data.size(); ++i)
        {
            tree.Remove(uOldest);
            tree.SetByte(uOldest, data[uRead++]);
            uOldest = (uOldest + 1) & WINDOW_MASK;
            uCurrent = (uCurrent + 1) & WINDOW_MASK;
            tree.Insert(uCurrent);
        }
        for (; i < uMatch; ++i)
        {
            tree.Remove(uOldest);
            uOldest = (uOldest + 1) & WINDOW_MASK;
            uCurrent = (uCurrent + 1) & WINDOW_MASK;
            if (--uLookAhead != 0)
            {
                tree.Insert(uCurrent);
            }
        }
    } while (uLookAhead > 0);

    if (uItemBytes > 0)
    {
        Flush();
    }
    return vecOutput;
}

} // namespace amber::formats
