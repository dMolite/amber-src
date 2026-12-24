/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    object_name.hpp
 * Purpose: Ownership of an object that a library such as OpenGL or OpenAL
 *          names with a number.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <cstdint>
#include <utility>

namespace amber
{

// Owns one name and releases it with pDelete when it is reset or destroyed,
// so it must not outlive the context of the library. Can be moved, not copied.
template <void (*pDelete)(std::uint32_t)> class CObjectName
{
public:
    CObjectName() = default;

    explicit CObjectName(std::uint32_t uName) : m_uName(uName)
    {
    }

    ~CObjectName()
    {
        Reset();
    }

    CObjectName(const CObjectName&) = delete;
    CObjectName& operator=(const CObjectName&) = delete;

    CObjectName(CObjectName&& other) noexcept : m_uName(std::exchange(other.m_uName, 0))
    {
    }

    CObjectName& operator=(CObjectName&& other) noexcept
    {
        if (this != &other)
        {
            Reset();
            m_uName = std::exchange(other.m_uName, 0);
        }
        return *this;
    }

    // Releasing 0 is skipped, as the functions only exist with a context.
    void Reset()
    {
        if (m_uName != 0)
        {
            pDelete(m_uName);
            m_uName = 0;
        }
    }

    // 0 while empty.
    std::uint32_t Get() const
    {
        return m_uName;
    }

private:
    std::uint32_t m_uName = 0;
};

} // namespace amber
