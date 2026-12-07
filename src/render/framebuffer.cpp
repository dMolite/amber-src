/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    framebuffer.cpp
 * Purpose: Building, binding and releasing a framebuffer, see framebuffer.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "render/framebuffer.hpp"

#include "core/log.hpp"

namespace amber
{

CFramebuffer::~CFramebuffer()
{
    Reset();
}

bool CFramebuffer::Resize(int iWidth, int iHeight)
{
    if (iWidth == m_iWidth && iHeight == m_iHeight && m_uFramebuffer != 0)
    {
        return true;
    }
    Reset();
    // A minimised window has no pixels; that is no error.
    if (iWidth <= 0 || iHeight <= 0)
    {
        return false;
    }

    // One level only: the picture is shown at its own size.
    gl::CreateTextures(GL_TEXTURE_2D, 1, &m_uColour);
    gl::TextureStorage2D(m_uColour, 1, GL_RGBA8, iWidth, iHeight);
    gl::TextureParameteri(m_uColour, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    gl::TextureParameteri(m_uColour, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    gl::TextureParameteri(m_uColour, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    gl::TextureParameteri(m_uColour, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    // The depth is never read, so a renderbuffer is enough.
    gl::CreateRenderbuffers(1, &m_uDepth);
    gl::NamedRenderbufferStorage(m_uDepth, GL_DEPTH_COMPONENT24, iWidth, iHeight);

    gl::CreateFramebuffers(1, &m_uFramebuffer);
    gl::NamedFramebufferTexture(m_uFramebuffer, GL_COLOR_ATTACHMENT0, m_uColour, 0);
    gl::NamedFramebufferRenderbuffer(m_uFramebuffer, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, m_uDepth);

    const GLenum eStatus = gl::CheckNamedFramebufferStatus(m_uFramebuffer, GL_FRAMEBUFFER);
    if (eStatus != GL_FRAMEBUFFER_COMPLETE)
    {
        LogError("Framebuffer of {} x {} pixels is incomplete ({:#x})", iWidth, iHeight, eStatus);
        Reset();
        return false;
    }
    m_iWidth = iWidth;
    m_iHeight = iHeight;
    return true;
}

void CFramebuffer::Bind() const
{
    gl::BindFramebuffer(GL_FRAMEBUFFER, m_uFramebuffer);
    gl::Viewport(0, 0, m_iWidth, m_iHeight);
}

void CFramebuffer::BindWindow()
{
    gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
}

void CFramebuffer::CopyToWindow(int iWidth, int iHeight) const
{
    BindWindow();
    gl::BlitNamedFramebuffer(m_uFramebuffer, 0, 0, 0, m_iWidth, m_iHeight, 0, 0, iWidth, iHeight, GL_COLOR_BUFFER_BIT,
                             GL_LINEAR);
}

void CFramebuffer::Reset()
{
    if (m_uFramebuffer != 0)
    {
        gl::DeleteFramebuffers(1, &m_uFramebuffer);
    }
    if (m_uDepth != 0)
    {
        gl::DeleteRenderbuffers(1, &m_uDepth);
    }
    if (m_uColour != 0)
    {
        gl::DeleteTextures(1, &m_uColour);
    }
    m_uFramebuffer = 0;
    m_uDepth = 0;
    m_uColour = 0;
    m_iWidth = 0;
    m_iHeight = 0;
}

} // namespace amber
