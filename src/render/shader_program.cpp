/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    shader_program.cpp
 * Purpose: Building and using a shader program, see shader_program.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "render/shader_program.hpp"

#include "core/log.hpp"
#include "render/gl/gl_loader.hpp"

#include <array>

namespace amber
{

namespace
{

constexpr GLsizei LOG_SIZE = 1024;

// Returns 0 on failure. szProgram names the program in the log.
GLuint CompileShader(GLenum eType, const char* szProgram, const char* szSource)
{
    // The version line comes first; the sources start below it. Line 1 is
    // then the first line of the source again, as in the messages of the
    // compiler.
    const std::array<const GLchar*, 3> parts = {gl::SHADER_VERSION, "\n#line 1\n", szSource};
    const GLuint uShader = gl::CreateShader(eType);
    gl::ShaderSource(uShader, static_cast<GLsizei>(parts.size()), parts.data(), nullptr);
    gl::CompileShader(uShader);

    GLint iStatus = GL_FALSE;
    gl::GetShaderiv(uShader, GL_COMPILE_STATUS, &iStatus);
    if (iStatus != GL_TRUE)
    {
        std::array<char, LOG_SIZE> szLog{};
        gl::GetShaderInfoLog(uShader, LOG_SIZE, nullptr, szLog.data());
        LogError("The {} shader of '{}' does not compile: {}", eType == GL_VERTEX_SHADER ? "vertex" : "fragment",
                 szProgram, szLog.data());
        gl::DeleteShader(uShader);
        return 0;
    }
    return uShader;
}

} // namespace

bool CShaderProgram::Create(const char* szName, const char* szVertexShader, const char* szFragmentShader)
{
    Reset();
    const GLuint uVertexShader = CompileShader(GL_VERTEX_SHADER, szName, szVertexShader);
    const GLuint uFragmentShader = CompileShader(GL_FRAGMENT_SHADER, szName, szFragmentShader);
    if (uVertexShader == 0 || uFragmentShader == 0)
    {
        // Deleting 0 is allowed and does nothing.
        gl::DeleteShader(uVertexShader);
        gl::DeleteShader(uFragmentShader);
        return false;
    }

    const GLuint uProgram = gl::CreateProgram();
    gl::AttachShader(uProgram, uVertexShader);
    gl::AttachShader(uProgram, uFragmentShader);
    gl::LinkProgram(uProgram);
    // The program keeps what it needs.
    gl::DeleteShader(uVertexShader);
    gl::DeleteShader(uFragmentShader);

    GLint iStatus = GL_FALSE;
    gl::GetProgramiv(uProgram, GL_LINK_STATUS, &iStatus);
    if (iStatus != GL_TRUE)
    {
        std::array<char, LOG_SIZE> szLog{};
        gl::GetProgramInfoLog(uProgram, LOG_SIZE, nullptr, szLog.data());
        LogError("Shader linking of '{}' failed: {}", szName, szLog.data());
        gl::DeleteProgram(uProgram);
        return false;
    }
    gl::Label(GL_PROGRAM, uProgram, szName);
    // The messages of the driver name the program by its number.
    LogDebug("Shader program {} is '{}'", uProgram, szName);
    m_name = CGlName<&DeleteGlProgram>(uProgram);
    return true;
}

void CShaderProgram::Use() const
{
    gl::UseProgram(m_name.Get());
}

void CShaderProgram::Release()
{
    gl::UseProgram(0);
}

int CShaderProgram::GetLocation(const char* szName) const
{
    return gl::GetUniformLocation(m_name.Get(), szName);
}

void CShaderProgram::Set(int iLocation, bool bValue) const
{
    gl::ProgramUniform1i(m_name.Get(), iLocation, bValue ? 1 : 0);
}

void CShaderProgram::Set(int iLocation, float flValue) const
{
    gl::ProgramUniform1f(m_name.Get(), iLocation, flValue);
}

void CShaderProgram::Set(int iLocation, const SVector2& value) const
{
    gl::ProgramUniform2f(m_name.Get(), iLocation, value.flX, value.flY);
}

void CShaderProgram::Set(int iLocation, const SVector3& value) const
{
    gl::ProgramUniform3f(m_name.Get(), iLocation, value.flX, value.flY, value.flZ);
}

void CShaderProgram::Set(int iLocation, const SMatrix4& value) const
{
    gl::ProgramUniformMatrix4fv(m_name.Get(), iLocation, 1, GL_FALSE, value.flValues.data());
}

} // namespace amber
