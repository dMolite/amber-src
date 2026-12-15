/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    buffer.cpp
 * Purpose: Creating and writing a buffer, see buffer.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "render/buffer.hpp"

#include "render/gl/gl_loader.hpp"

namespace amber
{

namespace
{

// The storage of a buffer has a fixed size; it can only be replaced.
CGlName<&DeleteGlBuffer> NewBuffer(std::span<const std::byte> data, GLbitfield uFlags, const char* szName)
{
    GLuint uBuffer = 0;
    gl::CreateBuffers(1, &uBuffer);
    gl::NamedBufferStorage(uBuffer, static_cast<GLsizeiptr>(data.size()), data.data(), uFlags);
    gl::Label(GL_BUFFER, uBuffer, szName);
    return CGlName<&DeleteGlBuffer>(uBuffer);
}

} // namespace

void CBuffer::Create(std::span<const std::byte> data, const char* szName)
{
    Reset();
    // OpenGL refuses storage of no bytes.
    if (data.empty())
    {
        return;
    }
    m_name = NewBuffer(data, 0, szName);
    m_uSize = data.size();
}

void CBuffer::Write(std::span<const std::byte> data, const char* szName)
{
    if (data.empty())
    {
        return;
    }
    if (m_bWritable && data.size() <= m_uSize)
    {
        gl::NamedBufferSubData(m_name.Get(), 0, static_cast<GLsizeiptr>(data.size()), data.data());
        return;
    }
    Reset();
    m_name = NewBuffer(data, GL_DYNAMIC_STORAGE_BIT, szName);
    m_uSize = data.size();
    m_bWritable = true;
}

void CBuffer::Reset()
{
    m_name.Reset();
    m_uSize = 0;
    m_bWritable = false;
}

} // namespace amber
