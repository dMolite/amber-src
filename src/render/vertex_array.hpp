/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    vertex_array.hpp
 * Purpose: A vertex array: which buffers feed a shader and where in each
 *          vertex its inputs lie.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "render/gl_name.hpp"

#include <cstddef>
#include <cstdint>

namespace amber
{

class CBuffer;

class CVertexArray
{
public:
    // Replaces the vertex array by an empty one. szName labels it for
    // debuggers.
    void Create(const char* szName);

    void Reset()
    {
        m_name.Reset();
    }

    bool IsEmpty() const
    {
        return m_name.Get() == 0;
    }

    // Binding uBinding reads its vertices from buffer, uStride bytes apart.
    // Needed again whenever the buffer gets a new number.
    void SetBuffer(std::uint32_t uBinding, const CBuffer& buffer, std::size_t uStride);

    // The shader input at uLocation is iComponents floats, uOffset bytes into
    // each vertex of binding uBinding.
    void AddAttribute(std::uint32_t uLocation, int iComponents, std::size_t uOffset, std::uint32_t uBinding);

    // Binding uBinding advances once per instance instead of once per vertex.
    void SetPerInstance(std::uint32_t uBinding);

    // Makes the vertex array the one that draws.
    void Bind() const;
    // Leaves no vertex array bound.
    static void Release();

private:
    CGlName<&DeleteGlVertexArray> m_name;
};

} // namespace amber
