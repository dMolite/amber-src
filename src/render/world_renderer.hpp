/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    world_renderer.hpp
 * Purpose: Draws a world (world/world.hpp) with its terrain, fog and sky for
 *          a camera that the caller moves, with the helper views of the
 *          development tools: hidden objects, triggers, terrain grid, boxes and
 *          the selection.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/texture.hpp"
#include "math/matrix.hpp"
#include "math/vector.hpp"
#include "render/scene_renderer.hpp"
#include "render/texture_cache.hpp"
#include "world/camera.hpp"
#include "world/mesh_data.hpp"
#include "world/world.hpp"

#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace amber
{

// What of the terrain is drawn.
enum class ETerrainView
{
    OFF,
    // The surface, if one could be built.
    SURFACE,
    // The edges of the cells, on the surface or else flat.
    GRID,
};

// Which box is drawn around every shown placement.
enum class EBoxView
{
    OFF,
    // The box around the vertices, along the axes of the model.
    COMPUTED,
    // The body the extra points of the model form: its edges if it is a box,
    // otherwise a small cross at every point.
    HULL,
};

// The view after eView, for a key that steps through them.
constexpr EBoxView NextBoxView(EBoxView eView)
{
    switch (eView)
    {
        case EBoxView::OFF:
            return EBoxView::COMPUTED;
        case EBoxView::COMPUTED:
            return EBoxView::HULL;
        case EBoxView::HULL:
            break;
    }
    return EBoxView::OFF;
}

// Objects which are not drawn in the game (volumes, bodies for collisions,
// hidden surfaces) are shown in the hidden color when asked for, whatever their
// material says; trigger volumes in their own. Channels from 0 to 1.
struct SWorldColors
{
    SVector3 hidden = {0.25F, 0.85F, 1.0F};
    SVector3 trigger = {0.95F, 0.3F, 0.85F};
    // The see-through copy over the selected placement.
    SVector3 selection = {1.0F, 0.66F, 0.15F};
};

// Needs the OpenGL context from BeginUpload or Load until destruction.
class CWorldRenderer
{
public:
    // Draws with upRenderer, if given, instead of a renderer of its own; its
    // meshes and textures are removed, its shaders are kept.
    explicit CWorldRenderer(std::unique_ptr<CSceneRenderer> upRenderer = nullptr);
    // Stops the thread that decodes the textures during the upload.
    ~CWorldRenderer();

    CWorldRenderer(const CWorldRenderer&) = delete;
    CWorldRenderer& operator=(const CWorldRenderer&) = delete;
    CWorldRenderer(CWorldRenderer&&) = delete;
    CWorldRenderer& operator=(CWorldRenderer&&) = delete;

    // Takes the world and starts handing it to the renderer. Returns false and
    // logs the reason if the renderer cannot be made or the level has no
    // placements.
    bool BeginUpload(SPreparedWorld data);

    // Hands the next texture, model or helper copy to the renderer, and after
    // the last one the rest. The textures are decoded on a thread of their
    // own meanwhile; if the next one is not ready yet, this waits a moment and
    // returns. Returns true once everything is uploaded; only then may the
    // world be drawn.
    bool UploadNext();

    // Uploads done and to do in all, for the progress of the upload.
    std::size_t GetUploadsDone() const
    {
        return m_uUploadsDone;
    }

    std::size_t GetUploadCount() const
    {
        return m_uUploadCount;
    }

    // PrepareWorld, BeginUpload and UploadNext at once, for the open container
    // of the .grf file at strPath. Both container and pTextures must outlive
    // the renderer; pTextures may be nullptr. Returns false and logs the reason.
    bool Load(const formats::CContainer& container, const std::string& strPath,
              const toolkit::SLevelTextures* pTextures);

    // Hands the renderer on to the world renderer of the next level without its
    // meshes and textures, so that its shaders need not be built again.
    // Afterwards this one can only be destroyed.
    std::unique_ptr<CSceneRenderer> TakeRenderer();

    // The world that is drawn; empty before BeginUpload.
    const CWorld& GetWorld() const
    {
        return *m_upWorld;
    }

    // Draws into the viewport 0, 0, iWidth, iHeight of the bound target.
    // flTime counts seconds and moves the clouds. Returns what was drawn.
    SDrawCounts Render(const SFlyCamera& camera, int iWidth, int iHeight, float flTime) const;

    // What is shown, for CWorld::Inspect and CWorld::IsShown.
    SShownParts GetShown() const
    {
        return {m_bShowHidden, m_bShowTriggers, m_eTerrainView != ETerrainView::OFF};
    }

    // The sphere around the selected placement, as it lies now; nothing
    // without a selection.
    std::optional<SBounds> GetSelectedSphere() const;

    // The colors of objects the game does not draw, of trigger volumes and of
    // the selection; also for what is shown already.
    void SetColors(const SWorldColors& colors);

    // Lays a see-through copy in the selection color over the placement at
    // uPlacement of SLevel::vecPlacements while it is shown; nothing for none.
    void SetSelected(std::optional<std::size_t> uPlacement);

    std::optional<std::size_t> GetSelected() const
    {
        return m_selected;
    }

    // Placements drawn with the current settings.
    std::size_t GetShownPlacements() const
    {
        return m_uShownPlacements;
    }

    ERenderStyle GetStyle() const
    {
        return m_eStyle;
    }

    void SetStyle(ERenderStyle eStyle)
    {
        m_eStyle = eStyle;
    }

    bool IsShowingHidden() const
    {
        return m_bShowHidden;
    }

    // Objects which are not drawn in the game are shown as helper objects.
    // Triggers have a setting of their own.
    void SetShowHidden(bool bShow);

    bool IsShowingTriggers() const
    {
        return m_bShowTriggers;
    }

    // Shows the volumes of the triggers in a color of their own.
    void SetShowTriggers(bool bShow);

    bool HasAtmosphere() const
    {
        return m_bAtmosphere;
    }

    // Fog and sky, as far as the level has them.
    void SetAtmosphere(bool bOn)
    {
        m_bAtmosphere = bOn;
    }

    bool HasRelief() const
    {
        return m_bRelief;
    }

    void SetRelief(bool bOn)
    {
        m_bRelief = bOn;
    }

    // Turns the placements by another convention, see CWorld::SetConvention.
    void SetConvention(std::size_t uConvention);

    ETerrainView GetTerrainView() const
    {
        return m_eTerrainView;
    }

    void SetTerrainView(ETerrainView eView);

    EBoxView GetBoxView() const
    {
        return m_eBoxView;
    }

    void SetBoxView(EBoxView eView);

private:
    // The surface with what lies on it.
    struct STerrainLook
    {
        // Numbers in the renderer: the surface and the objects laid onto it.
        std::vector<std::size_t> vecModels;
        std::vector<SVector3> vecLines;
    };

    // Uploads what follows the models and textures: sky and terrain.
    void FinishUpload();
    // Runs on the decoding thread: decodes m_vecTextureOrder one by one into
    // m_decoded, which holds a few at most.
    void DecodeTextures();
    // Ends the decoding thread, if it runs.
    void StopDecoding();
    // Hands the transformations of the shown placements to the renderer.
    void UpdateInstances();
    // Appends the lines of the box view around the level model uModel, placed
    // by transform.
    void AppendBox(std::size_t uModel, const SMatrix4& transform, std::vector<SVector3>& vecLines) const;
    // Shows the copy of the selected placement, if it is shown itself.
    void UpdateSelection();
    // A model that gets a see-through copy for its placements that are not
    // drawn, in the color of helper objects or of triggers.
    struct SHelperCopy
    {
        std::size_t uModel = 0;
        bool bTrigger = false;
    };
    void UploadHelperModel(const SHelperCopy& copy);
    // Hands the surface and what lies on it, or the flat grid, to the renderer.
    void UploadTerrain();
    // Hands what the current view of the terrain shows to the renderer.
    void ApplyTerrainView();
    // Draws the background for a camera at eye and returns the matching fog;
    // adds what it drew to counts.
    SFog DrawBackground(const SFlyCamera& camera, float flAspect, float flTime, SDrawCounts& counts) const;

    // Never null until TakeRenderer.
    std::unique_ptr<CSceneRenderer> m_upRenderer;
    // Loaded by the scene itself, nothing if the level has no texture files.
    std::unique_ptr<toolkit::SLevelTextures> m_upTextures;
    // The textures used: m_upTextures or those handed over; may be nullptr.
    const toolkit::SLevelTextures* m_pTextures = nullptr;
    // Never null; empty until BeginUpload.
    std::unique_ptr<CWorld> m_upWorld = std::make_unique<CWorld>();
    // Between BeginUpload and the end of the upload: what is still to upload.
    std::optional<SPreparedWorld> m_pending;
    std::optional<CTextureCache> m_textureCache;
    // What UploadNext hands over: the textures of the models and of the flat
    // terrain objects, in the order of their first use, then the models, then
    // the models that get a helper copy.
    std::vector<std::uint32_t> m_vecTextureOrder;
    std::vector<SHelperCopy> m_vecHelperQueue;
    // A texture decoded on the decoding thread; without image strError says why.
    struct SDecodedTexture
    {
        std::uint32_t uTextureId = 0;
        std::optional<formats::SImage> image;
        std::string strError;
    };
    std::thread m_decoder;
    std::mutex m_decodedMutex;
    std::condition_variable m_decodedChanged;
    // Guarded by m_decodedMutex.
    std::deque<SDecodedTexture> m_decoded;
    bool m_bStopDecoding = false;
    std::size_t m_uUploadsDone = 0;
    std::size_t m_uUploadCount = 0;
    // Number of every level model in the renderer.
    std::vector<std::size_t> m_vecRendererModels;
    // Per level model: the copy for placements which are not drawn, or no model,
    // and the copy for triggers.
    std::vector<std::size_t> m_vecHelperModels;
    std::vector<std::size_t> m_vecTriggerModels;
    // Per level model: the box around its vertices, and the box its extra
    // points form, if they form one.
    std::vector<SBox> m_vecModelBoxes;
    std::vector<std::optional<SBox>> m_vecHullBoxes;
    // Line sets in the renderer.
    std::size_t m_uTerrainLines = 0;
    std::size_t m_uBoxLines = 0;
    std::optional<std::size_t> m_selected;
    // Renderer models of the selection copies: per model, and per flat object
    // laid onto the surface. Made the first time they are needed.
    std::unordered_map<std::size_t, std::size_t> m_selectionModels;
    std::unordered_map<std::size_t, std::size_t> m_laidSelectionModels;
    // The renderer model of the copy shown now.
    std::optional<std::size_t> m_shownSelection;
    std::size_t m_uShownPlacements = 0;
    SWorldColors m_colors;
    ERenderStyle m_eStyle = ERenderStyle::TEXTURED;
    bool m_bShowHidden = false;
    bool m_bShowTriggers = false;
    bool m_bAtmosphere = true;
    bool m_bRelief = true;
    ETerrainView m_eTerrainView = ETerrainView::OFF;
    EBoxView m_eBoxView = EBoxView::OFF;
    // Nothing if there is no surface.
    std::optional<STerrainLook> m_terrainLook;
    // The next picture draws all ground tiles it needs at once, so that the
    // first one after loading or after the terrain is shown again is sharp.
    mutable bool m_bGroundPending = true;
    std::size_t m_uSkyTexture = NO_TEXTURE;
};

} // namespace amber
