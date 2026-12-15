/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    gl_loader.cpp
 * Purpose: Fetches the OpenGL function pointers, verifies the context version
 *          and forwards OpenGL debug messages to the log.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "render/gl/gl_loader.hpp"

#include "core/log.hpp"

#include <SDL3/SDL.h>

#include <string_view>

namespace amber::gl
{

// NOLINTBEGIN(readability-identifier-naming)
#define AMBER_GL_FUNCTION(TType, Name) TType Name = nullptr;
#include "render/gl/gl_functions.inl"
#undef AMBER_GL_FUNCTION
// NOLINTEND(readability-identifier-naming)

namespace
{

template <typename TFunction> bool LoadFunction(TFunction& pFunction, const char* szName)
{
    pFunction = reinterpret_cast<TFunction>(SDL_GL_GetProcAddress(szName));
    if (pFunction == nullptr)
    {
        LogError("OpenGL function '{}' is not available", szName);
        return false;
    }
    return true;
}

void APIENTRY OnDebugMessage(GLenum /*eSource*/, GLenum /*eType*/, GLuint uId, GLenum eSeverity, GLsizei iLength,
                             const GLchar* szMessage, const void* /*pUserData*/)
{
    // A negative length means the message is null-terminated.
    const std::string_view strMessage =
        iLength >= 0 ? std::string_view(szMessage, static_cast<size_t>(iLength)) : std::string_view(szMessage);

    switch (eSeverity)
    {
        case GL_DEBUG_SEVERITY_HIGH:
            LogError("OpenGL ({}): {}", uId, strMessage);
            break;
        case GL_DEBUG_SEVERITY_MEDIUM:
            LogWarning("OpenGL ({}): {}", uId, strMessage);
            break;
        default:
            LogDebug("OpenGL ({}): {}", uId, strMessage);
            break;
    }
}

} // namespace

bool Load()
{
    // Try every function, so that the log lists all missing ones at once.
    bool bComplete = true;
#define AMBER_GL_FUNCTION(TType, Name) bComplete = LoadFunction(Name, "gl" #Name) && bComplete;
#include "render/gl/gl_functions.inl"
#undef AMBER_GL_FUNCTION

    if (!bComplete)
    {
        return false;
    }

    GLint iMajor = 0;
    GLint iMinor = 0;
    GetIntegerv(GL_MAJOR_VERSION, &iMajor);
    GetIntegerv(GL_MINOR_VERSION, &iMinor);
    if (iMajor < REQUIRED_MAJOR_VERSION || (iMajor == REQUIRED_MAJOR_VERSION && iMinor < REQUIRED_MINOR_VERSION))
    {
        LogError("OpenGL {}.{} is required, the context only offers {}.{}", REQUIRED_MAJOR_VERSION,
                 REQUIRED_MINOR_VERSION, iMajor, iMinor);
        return false;
    }

    return true;
}

void Label(GLenum eKind, GLuint uName, const char* szName)
{
    if (szName != nullptr && uName != 0)
    {
        ObjectLabel(eKind, uName, -1, szName);
    }
}

void EnableDebugOutput()
{
    Enable(GL_DEBUG_OUTPUT);
    // Report inside the offending call, so a breakpoint shows the culprit.
    Enable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
    DebugMessageCallback(OnDebugMessage, nullptr);
    // Notifications are mostly driver chatter.
    DebugMessageControl(GL_DONT_CARE, GL_DONT_CARE, GL_DEBUG_SEVERITY_NOTIFICATION, 0, nullptr, GL_FALSE);
    LogInfo("OpenGL debug output enabled");
}

} // namespace amber::gl
