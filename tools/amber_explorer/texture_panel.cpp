/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    texture_panel.cpp
 * Purpose: The Texture panel of the explorer, see texture_panel.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "texture_panel.hpp"

#include "core/log.hpp"
#include "core/stopwatch.hpp"
#include "ui/theme.hpp"
#include "widgets.hpp"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace amber::explorer
{

namespace
{

constexpr float MIN_ZOOM = 0.125F;
constexpr float MAX_ZOOM = 32.0F;
// One step of the mouse wheel.
constexpr float ZOOM_STEP = 1.25F;
// Edge of a square of the chequered ground behind transparent texels, in
// pixels of the screen.
constexpr float CHECKER_SIZE = 8.0F;
// Height of the light above the texture while it follows the mouse.
constexpr float LIGHT_HEIGHT = 0.6F;
constexpr std::size_t BYTES_PER_TEXEL = 4;

ImTextureRef TextureRef(const CTexture& texture)
{
    return ImTextureRef(static_cast<ImTextureID>(texture.GetId()));
}

// Two shades of wood behind the picture, so that transparency shows.
void DrawChecker(ImDrawList& drawList, const ImVec2& min, const ImVec2& max)
{
    const ImU32 uDark = ImGui::GetColorU32(ui::palette::WOOD_LIGHT);
    const ImU32 uLight = ImGui::GetColorU32(ui::palette::WOOD_RAISED);
    drawList.AddRectFilled(min, max, uDark);
    // Only the squares in sight; a large zoom would make very many.
    const ImVec2 clipMin = drawList.GetClipRectMin();
    const ImVec2 clipMax = drawList.GetClipRectMax();
    const float flStartX = std::max(min.x, clipMin.x);
    const float flStartY = std::max(min.y, clipMin.y);
    const float flEndX = std::min(max.x, clipMax.x);
    const float flEndY = std::min(max.y, clipMax.y);
    const auto iFirstColumn = static_cast<int>((flStartX - min.x) / CHECKER_SIZE);
    const auto iFirstRow = static_cast<int>((flStartY - min.y) / CHECKER_SIZE);
    for (int iRow = iFirstRow; min.y + (static_cast<float>(iRow) * CHECKER_SIZE) < flEndY; ++iRow)
    {
        for (int iColumn = iFirstColumn + ((iFirstColumn + iRow + 1) % 2);
             min.x + (static_cast<float>(iColumn) * CHECKER_SIZE) < flEndX; iColumn += 2)
        {
            const ImVec2 squareMin(min.x + (static_cast<float>(iColumn) * CHECKER_SIZE),
                                   min.y + (static_cast<float>(iRow) * CHECKER_SIZE));
            const ImVec2 squareMax(std::min(squareMin.x + CHECKER_SIZE, max.x),
                                   std::min(squareMin.y + CHECKER_SIZE, max.y));
            drawList.AddRectFilled(squareMin, squareMax, uLight);
        }
    }
}

const char* ViewName(int iView)
{
    constexpr const char* NAMES[] = {"color", "relief", "lit"};
    return NAMES[iView];
}

} // namespace

void CTexturePanel::SetTextures(const toolkit::SLevelTextures* pTextures)
{
    m_pTextures = pTextures;
    m_shown.reset();
    m_image.reset();
    m_strError.clear();
    Reset();
}

void CTexturePanel::Reset()
{
    m_color.Reset();
    m_relief.Reset();
    m_lit.Reset();
}

void CTexturePanel::Show(std::optional<std::size_t> index)
{
    if (index == m_shown)
    {
        return;
    }
    m_shown = index;
    m_image.reset();
    m_strError.clear();
    m_hoveredTexel.reset();
    Reset();
    if (!index || m_pTextures == nullptr || *index >= m_pTextures->list.vecTextures.size())
    {
        return;
    }
    const toolkit::SLevelTexture& texture = m_pTextures->list.vecTextures[*index];
    const CStopwatch decodeTime;
    m_image = formats::DecodeTexture(m_pTextures->files.directory, *texture.pRecord, m_pTextures->files.vecPixels,
                                     m_strError);
    if (!m_image)
    {
        LogWarning("Cannot decode texture {:08X}: {}", texture.pRecord->uTextureId, m_strError);
        return;
    }
    const formats::SImage& image = *m_image;
    m_color.Create(image.uWidth, image.uHeight, image.vecRgba, ETextureFilter::SHARP);
    if (!image.vecNormals.empty())
    {
        m_relief.Create(image.uWidth, image.uHeight, image.vecNormals, ETextureFilter::SHARP);
        Relight(image);
    }
    else if (m_eView != EView::COLOR)
    {
        // Relief and Lit need a relief. The next texture starts in Color as
        // well; the earlier choice is not kept.
        m_eView = EView::COLOR;
        LogDebug("Texture view: color, the texture has no relief");
    }
    m_bFit = true;
    LogDebug("Showing texture {:08X}: {} x {}, {}{}decoded in {:.1f} ms", texture.pRecord->uTextureId, image.uWidth,
             image.uHeight, image.vecNormals.empty() ? "" : "relief, ", image.bTransparent ? "transparent, " : "",
             decodeTime.GetMilliseconds());
}

void CTexturePanel::Draw(const char* szName, bool* pOpen)
{
    if (ImGui::Begin(szName, pOpen))
    {
        if (m_pTextures == nullptr)
        {
            ImGui::TextColored(ui::palette::TEXT_MUTED, "No texture files open");
        }
        else if (!m_shown)
        {
            ImGui::TextColored(ui::palette::TEXT_MUTED,
                               "Select a texture in the Textures panel or follow a texture link in the Properties");
        }
        else
        {
            DrawHeader();
            if (m_image)
            {
                DrawToolbar(*m_image);
                DrawCanvas(*m_image);
            }
        }
    }
    ImGui::End();
}

// The name of the texture; its fields are in the Properties panel.
void CTexturePanel::DrawHeader()
{
    const toolkit::SLevelTexture& texture = m_pTextures->list.vecTextures[*m_shown];
    if (texture.strName.empty())
    {
        ImGui::TextColored(ui::palette::TEXT_DISABLED, "(no name) %08X", texture.pRecord->uTextureId);
    }
    else
    {
        ImGui::TextColored(ui::palette::AMBER, "%s", texture.strName.c_str());
    }
    if (!m_image)
    {
        ImGui::PushStyleColor(ImGuiCol_Text, ui::palette::RUST_LIGHT);
        ImGui::TextWrapped("Cannot decode: %s", m_strError.c_str());
        ImGui::PopStyleColor();
    }
}

// The views, Fit and 1:1, and the zoom.
void CTexturePanel::DrawToolbar(const formats::SImage& image)
{
    const bool bRelief = !image.vecNormals.empty();
    int iView = static_cast<int>(m_eView);
    const int iBefore = iView;
    ImGui::RadioButton("Color", &iView, static_cast<int>(EView::COLOR));
    ImGui::BeginDisabled(!bRelief);
    ImGui::SameLine();
    ImGui::RadioButton("Relief", &iView, static_cast<int>(EView::RELIEF));
    ImGui::SetItemTooltip(bRelief ? "The surface normals of the relief as colors" : "This texture has no relief");
    ImGui::SameLine();
    ImGui::RadioButton("Lit", &iView, static_cast<int>(EView::LIT));
    ImGui::SetItemTooltip(bRelief ? "Lit through the relief; the light follows the mouse"
                                  : "Not possible: Lit needs a relief");
    ImGui::EndDisabled();
    if (iView != iBefore)
    {
        m_eView = static_cast<EView>(iView);
        LogDebug("Texture view: {}", ViewName(iView));
    }

    ImGui::SameLine(0.0F, ImGui::GetFontSize() * 2.0F);
    if (ToggleButton("Fit", m_bFit, ui::palette::TEXT))
    {
        LogDebug("Texture zoom: {}", m_bFit ? "fit" : "free");
    }
    ImGui::SetItemTooltip("Fit the texture into the panel");
    ImGui::SameLine();
    if (ImGui::Button("1:1"))
    {
        m_bFit = false;
        m_flZoom = 1.0F;
        LogDebug("Texture zoom: 1:1");
    }
    ImGui::SetItemTooltip("One pixel of the screen per texel");
    ImGui::SameLine();
    ImGui::TextColored(ui::palette::TEXT_MUTED, "%.0f %%", static_cast<double>(m_flZoom * 100.0F));
}

void CTexturePanel::DrawCanvas(const formats::SImage& image)
{
    // One line below the picture tells about the texel under the mouse.
    const float flStatusHeight = ImGui::GetTextLineHeightWithSpacing();
    ImGui::BeginChild("canvas", ImVec2(0.0F, -flStatusHeight), ImGuiChildFlags_None,
                      ImGuiWindowFlags_HorizontalScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    const auto flWidth = static_cast<float>(image.uWidth);
    const auto flHeight = static_cast<float>(image.uHeight);
    const ImVec2 available = ImGui::GetContentRegionAvail();
    if (m_bFit && available.x > 0.0F && available.y > 0.0F)
    {
        m_flZoom = std::clamp(std::min(available.x / flWidth, available.y / flHeight), MIN_ZOOM, MAX_ZOOM);
    }
    const ImVec2 size(flWidth * m_flZoom, flHeight * m_flZoom);

    // Centered while it is smaller than the panel.
    const ImVec2 cursorStart = ImGui::GetCursorPos();
    ImVec2 cursor = cursorStart;
    if (size.x < available.x)
    {
        cursor.x += (available.x - size.x) * 0.5F;
    }
    if (size.y < available.y)
    {
        cursor.y += (available.y - size.y) * 0.5F;
    }
    ImGui::SetCursorPos(cursor);
    const ImVec2 imageMin = ImGui::GetCursorScreenPos();
    if (image.bTransparent)
    {
        DrawChecker(*ImGui::GetWindowDrawList(), imageMin, ImVec2(imageMin.x + size.x, imageMin.y + size.y));
    }

    if (m_eView == EView::LIT)
    {
        FollowLight(image, imageMin, size);
    }
    const CTexture& shown = m_eView == EView::RELIEF ? m_relief : (m_eView == EView::LIT ? m_lit : m_color);
    // The game stores the rows from the bottom up.
    ImGui::Image(TextureRef(shown), size, ImVec2(0.0F, 1.0F), ImVec2(1.0F, 0.0F));

    m_hoveredTexel.reset();
    if (ImGui::IsItemHovered())
    {
        const ImVec2 mouse = ImGui::GetIO().MousePos;
        const auto uX = static_cast<std::uint32_t>(std::clamp((mouse.x - imageMin.x) / m_flZoom, 0.0F, flWidth - 1.0F));
        const auto uY =
            static_cast<std::uint32_t>(std::clamp((mouse.y - imageMin.y) / m_flZoom, 0.0F, flHeight - 1.0F));
        m_hoveredTexel = std::array<std::uint32_t, 2>{uX, uY};
    }
    if (ImGui::IsWindowHovered())
    {
        ZoomWithWheel(imageMin, cursorStart);
    }
    ImGui::EndChild();

    DrawTexelInfo(image);
}

void CTexturePanel::DrawTexelInfo(const formats::SImage& image) const
{
    if (m_hoveredTexel)
    {
        const auto [uX, uY] = *m_hoveredTexel;
        // The row in the file, which starts at the bottom.
        const std::size_t uTexel = ((std::size_t{image.uHeight - 1 - uY} * image.uWidth) + uX) * BYTES_PER_TEXEL;
        const std::uint8_t* pColor = &image.vecRgba[uTexel];
        ImGui::TextColored(ui::palette::TEXT_MUTED, "Texel %u, %u   color %u %u %u   alpha %u", uX, uY, pColor[0],
                           pColor[1], pColor[2], pColor[3]);
        if (!image.vecNormals.empty())
        {
            const std::uint8_t* pNormal = &image.vecNormals[uTexel];
            ImGui::SameLine();
            ImGui::TextColored(ui::palette::TEXT_MUTED, "  normal %u %u %u", pNormal[0], pNormal[1], pNormal[2]);
        }
    }
    else
    {
        ImGui::TextColored(ui::palette::TEXT_DISABLED, "Mouse wheel zooms");
    }
}

void CTexturePanel::ZoomWithWheel(const ImVec2& imageMin, const ImVec2& cursorStart)
{
    const ImGuiIO& io = ImGui::GetIO();
    if (io.MouseWheel == 0.0F)
    {
        return;
    }
    const float flOld = m_flZoom;
    const float flNew = std::clamp(flOld * std::pow(ZOOM_STEP, io.MouseWheel), MIN_ZOOM, MAX_ZOOM);
    if (flNew == flOld)
    {
        return;
    }
    // The point of the texture under the mouse stays there.
    const ImVec2 windowPos = ImGui::GetWindowPos();
    const float flTextureX = (io.MousePos.x - imageMin.x) / flOld;
    const float flTextureY = (io.MousePos.y - imageMin.y) / flOld;
    ImGui::SetScrollX(std::max(cursorStart.x + (flTextureX * flNew) - (io.MousePos.x - windowPos.x), 0.0F));
    ImGui::SetScrollY(std::max(cursorStart.y + (flTextureY * flNew) - (io.MousePos.y - windowPos.y), 0.0F));
    m_flZoom = flNew;
    m_bFit = false;
}

// While the mouse is over the picture, the light comes from its direction, seen
// from the middle of the picture.
void CTexturePanel::FollowLight(const formats::SImage& image, const ImVec2& imageMin, const ImVec2& imageSize)
{
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    if (!ImGui::IsWindowHovered() || mouse.x < imageMin.x || mouse.y < imageMin.y ||
        mouse.x > imageMin.x + imageSize.x || mouse.y > imageMin.y + imageSize.y)
    {
        return;
    }
    const float flX = std::clamp(((mouse.x - imageMin.x) / imageSize.x * 2.0F) - 1.0F, -1.0F, 1.0F);
    // The rows of the texture run upwards in the picture.
    const float flY = std::clamp(1.0F - ((mouse.y - imageMin.y) / imageSize.y * 2.0F), -1.0F, 1.0F);
    m_light = {flX, flY, LIGHT_HEIGHT};
    Relight(image);
}

void CTexturePanel::Relight(const formats::SImage& image)
{
    if (m_light == m_litLight && m_lit.GetId() != 0)
    {
        return;
    }
    m_litLight = m_light;
    const std::vector<std::uint8_t> vecLit = toolkit::LightTexture(image, m_light);
    m_lit.Create(image.uWidth, image.uHeight, vecLit, ETextureFilter::SHARP);
}

} // namespace amber::explorer
