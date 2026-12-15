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
#include "render/gl/gl_loader.hpp"

namespace amber
{

CFramebuffer::~CFramebuffer()
{
    Reset();
}

bool CFramebuffer::Resize(int iWidth, int iHeight)
{
    if (iWidth == m_iWidth && iHeight == m_iHeight && m_framebuffer.Get() != 0)
    {
        return true;
    }
    Reset();
    // A minimized window has no pixels; that is no error.
    if (iWidth <= 0 || iHeight <= 0)
    {
        return false;
    }

    m_color.CreateTarget(iWidth, iHeight, "framebuffer color");

    GLuint uDepth = 0;
    gl::CreateRenderbuffers(1, &uDepth);
    gl::NamedRenderbufferStorage(uDepth, GL_DEPTH_COMPONENT24, iWidth, iHeight);
    gl::Label(GL_RENDERBUFFER, uDepth, "framebuffer depth");
    m_depth = CGlName<&DeleteGlRenderbuffer>(uDepth);

    GLuint uFramebuffer = 0;
    gl::CreateFramebuffers(1, &uFramebuffer);
    gl::NamedFramebufferTexture(uFramebuffer, GL_COLOR_ATTACHMENT0, m_color.GetId(), 0);
    gl::NamedFramebufferRenderbuffer(uFramebuffer, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, uDepth);
    gl::Label(GL_FRAMEBUFFER, uFramebuffer, "framebuffer");
    m_framebuffer = CGlName<&DeleteGlFramebuffer>(uFramebuffer);

    const GLenum eStatus = gl::CheckNamedFramebufferStatus(uFramebuffer, GL_FRAMEBUFFER);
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
    gl::BindFramebuffer(GL_FRAMEBUFFER, m_framebuffer.Get());
    gl::Viewport(0, 0, m_iWidth, m_iHeight);
}

void CFramebuffer::BindWindow()
{
    gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
}

void CFramebuffer::CopyToWindow(int iWidth, int iHeight) const
{
    BindWindow();
    gl::BlitNamedFramebuffer(m_framebuffer.Get(), 0, 0, 0, m_iWidth, m_iHeight, 0, 0, iWidth, iHeight,
                             GL_COLOR_BUFFER_BIT, GL_LINEAR);
}

void CFramebuffer::Reset()
{
    // The framebuffer first, then what it holds.
    m_framebuffer.Reset();
    m_depth.Reset();
    m_color.Reset();
    m_iWidth = 0;
    m_iHeight = 0;
}

} // namespace amber
