/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    shader_program.hpp
 * Purpose: A shader program from a vertex and a fragment shader, with the
 *          version line in front and errors in the log, and its uniforms
 *          set by location or by name.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "math/matrix.hpp"
#include "math/vector.hpp"
#include "render/gl_name.hpp"

#include <cstdint>

namespace amber
{

class CShaderProgram
{
public:
    // Replaces the program by one built from the two shaders. Their sources
    // start below the version line, which is put in front of them. szName
    // labels the program for debuggers and the log. Returns false and logs the
    // reason; the program is then empty.
    bool Create(const char* szName, const char* szVertexShader, const char* szFragmentShader);

    void Reset()
    {
        m_name.Reset();
    }

    bool IsEmpty() const
    {
        return m_name.Get() == 0;
    }

    // Makes the program the one that draws.
    void Use() const;
    // Leaves no program in use.
    static void Release();

    // -1 if the program has no such uniform, or the shader compiler removed
    // it as unused; setting -1 does nothing.
    int GetLocation(const char* szName) const;

    // The program need not be in use.
    void Set(int iLocation, bool bValue) const;
    void Set(int iLocation, float flValue) const;
    void Set(int iLocation, const SVector2& value) const;
    void Set(int iLocation, const SVector3& value) const;
    void Set(int iLocation, const SMatrix4& value) const;

    // The same by name, for uniforms that are set rarely.
    template <typename TValue> void Set(const char* szName, const TValue& value) const
    {
        Set(GetLocation(szName), value);
    }

private:
    CGlName<&DeleteGlProgram> m_name;
};

} // namespace amber
