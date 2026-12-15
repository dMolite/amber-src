/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    framebuffer.hpp
 * Purpose: A picture that is drawn into instead of the window, with a color
 *          texture to show it elsewhere and a depth buffer for 3D scenes.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "render/gl_name.hpp"
#include "render/texture.hpp"

namespace amber
{

// Owns its OpenGL objects, so it must not outlive the OpenGL context.
class CFramebuffer
{
public:
    CFramebuffer() = default;
    ~CFramebuffer();

    CFramebuffer(const CFramebuffer&) = delete;
    CFramebuffer& operator=(const CFramebuffer&) = delete;
    CFramebuffer(CFramebuffer&&) = delete;
    CFramebuffer& operator=(CFramebuffer&&) = delete;

    // Gives the picture this size in pixels. It is only built again if the size
    // changed, so this can be called every frame; the content is lost then.
    // Returns false for a size without pixels, and logs the reason if the
    // driver cannot build it; the framebuffer is empty then.
    bool Resize(int iWidth, int iHeight);

    // Directs drawing into the picture and sets the viewport to all of it.
    void Bind() const;

    // Directs drawing back into the window.
    static void BindWindow();

    // Copies the picture into the window, whose drawable area has this size in
    // pixels; it is stretched if the sizes differ. Leaves the window bound.
    void CopyToWindow(int iWidth, int iHeight) const;

    void Reset();

    // The color texture, rows from bottom to top like every OpenGL picture.
    // Empty while the framebuffer is.
    const CTexture& GetColorTexture() const
    {
        return m_color;
    }

    int GetWidth() const
    {
        return m_iWidth;
    }

    int GetHeight() const
    {
        return m_iHeight;
    }

private:
    CGlName<&DeleteGlFramebuffer> m_framebuffer;
    CTexture m_color;
    // The depth is never read, so a renderbuffer is enough.
    CGlName<&DeleteGlRenderbuffer> m_depth;
    int m_iWidth = 0;
    int m_iHeight = 0;
};

} // namespace amber
