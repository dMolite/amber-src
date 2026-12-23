/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    render_state.cpp
 * Purpose: Setting the render state and clearing the picture, see
 *          render_state.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "render/render_state.hpp"

#include "render/gl/gl_loader.hpp"

namespace amber
{

namespace
{

void Switch(GLenum eCapability, bool bOn)
{
    if (bOn)
    {
        gl::Enable(eCapability);
    }
    else
    {
        gl::Disable(eCapability);
    }
}

} // namespace

void ApplyRenderState(const SRenderState& state)
{
    Switch(GL_DEPTH_TEST, state.bDepthTest);
    gl::DepthMask(state.bDepthWrite ? GL_TRUE : GL_FALSE);
    Switch(GL_BLEND, state.eBlend != EBlend::NONE);
    if (state.eBlend == EBlend::ALPHA)
    {
        gl::BlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }
    else if (state.eBlend == EBlend::LAYERS)
    {
        gl::BlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    }
    gl::PolygonMode(GL_FRONT_AND_BACK, state.bWireframe ? GL_LINE : GL_FILL);
    Switch(GL_POLYGON_OFFSET_FILL, state.bDepthOffset);
    Switch(GL_POLYGON_OFFSET_LINE, state.bDepthOffset);
    gl::PolygonOffset(state.flOffsetSlope, state.flOffsetSteps);
    // Only FillRectangle uses it, and leaves it off.
    gl::Disable(GL_SCISSOR_TEST);
}

void ClearPicture(int iWidth, int iHeight, const SVector3& color)
{
    gl::Viewport(0, 0, iWidth, iHeight);
    // Clearing obeys the scissor test and the depth mask, so both are opened.
    gl::Disable(GL_SCISSOR_TEST);
    gl::DepthMask(GL_TRUE);
    gl::ClearColor(color.flX, color.flY, color.flZ, 1.0F);
    gl::Clear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void FillRectangle(int iX, int iY, int iWidth, int iHeight, const SVector3& color)
{
    // Clearing inside a scissor rectangle fills it without a shader.
    gl::Enable(GL_SCISSOR_TEST);
    gl::Scissor(iX, iY, iWidth, iHeight);
    gl::ClearColor(color.flX, color.flY, color.flZ, 1.0F);
    gl::Clear(GL_COLOR_BUFFER_BIT);
    gl::Disable(GL_SCISSOR_TEST);
}

} // namespace amber
