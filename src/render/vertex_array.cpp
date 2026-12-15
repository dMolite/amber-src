/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    vertex_array.cpp
 * Purpose: Setting up a vertex array, see vertex_array.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "render/vertex_array.hpp"

#include "render/buffer.hpp"
#include "render/gl/gl_loader.hpp"

namespace amber
{

void CVertexArray::Create(const char* szName)
{
    GLuint uArray = 0;
    gl::CreateVertexArrays(1, &uArray);
    gl::Label(GL_VERTEX_ARRAY, uArray, szName);
    m_name = CGlName<&DeleteGlVertexArray>(uArray);
}

void CVertexArray::SetBuffer(std::uint32_t uBinding, const CBuffer& buffer, std::size_t uStride)
{
    gl::VertexArrayVertexBuffer(m_name.Get(), uBinding, buffer.GetId(), 0, static_cast<GLsizei>(uStride));
}

void CVertexArray::AddAttribute(std::uint32_t uLocation, int iComponents, std::size_t uOffset, std::uint32_t uBinding)
{
    const GLuint uArray = m_name.Get();
    gl::EnableVertexArrayAttrib(uArray, uLocation);
    gl::VertexArrayAttribFormat(uArray, uLocation, iComponents, GL_FLOAT, GL_FALSE, static_cast<GLuint>(uOffset));
    gl::VertexArrayAttribBinding(uArray, uLocation, uBinding);
}

void CVertexArray::SetPerInstance(std::uint32_t uBinding)
{
    gl::VertexArrayBindingDivisor(m_name.Get(), uBinding, 1);
}

void CVertexArray::Bind() const
{
    gl::BindVertexArray(m_name.Get());
}

void CVertexArray::Release()
{
    gl::BindVertexArray(0);
}

} // namespace amber
