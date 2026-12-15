/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    buffer.hpp
 * Purpose: A buffer of the graphics card for vertices or instances: created
 *          once from data, or written again and again.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "render/gl_name.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace amber
{

class CBuffer
{
public:
    // Replaces the buffer by one that holds data and is never written again.
    // szName labels it for debuggers. Empty data leaves the buffer empty.
    void Create(std::span<const std::byte> data, const char* szName);

    // Writes data from the start. A buffer that is empty, too small or made
    // with Create is first replaced by a new one of the size of data, which
    // gets a new number: vertex arrays then need it again. Empty data writes
    // nothing.
    void Write(std::span<const std::byte> data, const char* szName);

    void Reset();

    bool IsEmpty() const
    {
        return m_name.Get() == 0;
    }

    // 0 while empty.
    std::uint32_t GetId() const
    {
        return m_name.Get();
    }

private:
    CGlName<&DeleteGlBuffer> m_name;
    std::size_t m_uSize = 0;
    bool m_bWritable = false;
};

} // namespace amber
