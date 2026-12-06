/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    texture_panel.hpp
 * Purpose: The Texture panel of the explorer: one texture of the level in its
 *          colours, as relief or lit through the relief, with zoom.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/texture.hpp"
#include "render/texture.hpp"
#include "toolkit/textures.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

struct ImVec2;

namespace amber::explorer
{

class CTexturePanel
{
public:
    // The textures pTextures stand for must stay valid until the next call;
    // nullptr when there are none. Forgets the texture shown.
    void SetTextures(const toolkit::SLevelTextures* pTextures);

    // Shows the texture at this position in the list of the level; decodes it
    // only when it changes.
    void Show(std::optional<std::size_t> index);

    // True while a texture is decoded and shown.
    bool HasImage() const
    {
        return m_image.has_value();
    }

    // The decoded texture shown; nullptr if there is none.
    const formats::SImage* GetImage() const
    {
        return m_image ? &*m_image : nullptr;
    }

    // Draws the panel as window szName; pOpen is cleared by its close button.
    void Draw(const char* szName, bool* pOpen);

    // Frees the OpenGL textures; call before the context goes away.
    void Reset();

private:
    enum class EView
    {
        COLOUR,
        RELIEF,
        LIT,
    };

    void DrawHeader();
    void DrawToolbar(const formats::SImage& image);
    void DrawCanvas(const formats::SImage& image);
    void DrawTexelInfo(const formats::SImage& image) const;
    // Zooms by the mouse wheel around the point under the mouse.
    void ZoomWithWheel(const ImVec2& imageMin, const ImVec2& cursorStart);
    void FollowLight(const formats::SImage& image, const ImVec2& imageMin, const ImVec2& imageSize);
    void Relight(const formats::SImage& image);
    EView ShownView(const formats::SImage& image) const;

    const toolkit::SLevelTextures* m_pTextures = nullptr;
    std::optional<std::size_t> m_shown;
    std::optional<formats::SImage> m_image;
    std::string m_strError;
    CTexture m_colour;
    CTexture m_relief;
    CTexture m_lit;
    EView m_eView = EView::COLOUR;
    // Texels per texel of the texture on the screen; set by the window size
    // while m_bFit is on.
    float m_flZoom = 1.0F;
    bool m_bFit = true;
    // Where the light comes from in the view Lit, and where it came from when
    // m_lit was made.
    toolkit::CLightDirection m_light = {-0.5F, 0.5F, 0.7F};
    toolkit::CLightDirection m_litLight = {};
    // The texel under the mouse, counted from the top left of the picture.
    std::optional<std::array<std::uint32_t, 2>> m_hoveredTexel;
};

} // namespace amber::explorer
