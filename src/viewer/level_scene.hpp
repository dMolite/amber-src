/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    level_scene.hpp
 * Purpose: All placements of a level with its terrain, fog and sky, drawn for
 *          a camera that the caller moves.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/container.hpp"
#include "math/vector.hpp"
#include "render/scene_renderer.hpp"
#include "render/texture_cache.hpp"
#include "world/camera.hpp"
#include "world/level.hpp"
#include "world/mesh_data.hpp"
#include "world/picking.hpp"
#include "world/terrain_surface.hpp"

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
#include <utility>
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

// What a ray from the camera meets.
struct SSceneHit
{
    // Positions in SLevel::vecPlacements: the nearest shown object in front of
    // the surface, and the nearest one behind it, which the surface hides.
    std::optional<std::size_t> seen;
    std::optional<std::size_t> hidden;
    // Where the ray meets the surface, if the terrain is shown.
    std::optional<SVector3> ground;
    // The flat object laid onto the surface where the ray meets it, the one on
    // top if several lie there.
    std::optional<std::size_t> laid;
};

// Where a sphere of the level lies in a view.
struct SViewCircle
{
    // The middle, from -1 at the left to 1 at the right and from -1 at the
    // bottom to 1 at the top; behind the camera only the direction to it.
    float flX = 0.0F;
    float flY = 0.0F;
    // In the units of flY, so a half of the height of the view is 1.
    float flRadius = 0.0F;
    // From the camera to the middle.
    float flDistance = 0.0F;
    bool bInFront = false;
};

// A line of the level as it lies in a view, cut off where it passes behind the
// camera. The points in the units of SViewCircle::flX and flY.
struct SViewLine
{
    float flX0 = 0.0F;
    float flY0 = 0.0F;
    float flX1 = 0.0F;
    float flY1 = 0.0F;
};

// What a scene needs of a level before it uses OpenGL, read and computed by
// CLevelScene::Prepare on any thread.
struct SLevelSceneData
{
    // UTF-8 path of the .grf file, for the log.
    std::string strPath;
    SLevel level;
    // Loaded by Prepare itself when it was given no textures; may be nullptr.
    std::unique_ptr<toolkit::SLevelTextures> upTextures;
    // The textures used: upTextures or those handed to Prepare; may be nullptr.
    const toolkit::SLevelTextures* pTextures = nullptr;
    std::optional<formats::SImage> sky;
    // The surface of the terrain, if one could be built.
    std::optional<STerrainSurface> surface;
    // The flat terrain objects laid onto the surface, as one model drawn over
    // it, and per placement whether it is one of them.
    std::optional<SLevelModel> draped;
    std::vector<bool> vecDraped;
    // Without a surface: the edges of the terrain cells, flat at the middle
    // height of the placements.
    std::vector<SVector3> vecFlatGrid;
};

// Objects which are not drawn in the game (volumes, bodies for collisions,
// hidden surfaces) are shown in the hidden color when asked for, whatever their
// material says; trigger volumes in their own. Channels from 0 to 1.
struct SLevelColors
{
    SVector3 hidden = {0.25F, 0.85F, 1.0F};
    SVector3 trigger = {0.95F, 0.3F, 0.85F};
    // The see-through copy over the selected placement.
    SVector3 selection = {1.0F, 0.66F, 0.15F};
};

// Needs the OpenGL context from BeginUpload or Load until destruction.
class CLevelScene
{
public:
    // Draws with upRenderer, if given, instead of a renderer of its own; its
    // meshes and textures are removed, its shaders are kept.
    explicit CLevelScene(std::unique_ptr<CSceneRenderer> upRenderer = nullptr);
    // Stops the thread that decodes the textures during the upload.
    ~CLevelScene();

    CLevelScene(const CLevelScene&) = delete;
    CLevelScene& operator=(const CLevelScene&) = delete;
    CLevelScene(CLevelScene&&) = delete;
    CLevelScene& operator=(CLevelScene&&) = delete;

    // Reads a .grf file (UTF-8 path) and the textures beside it, without
    // OpenGL. Returns nothing and logs the reason. pProgress, if given, gets
    // the parts of the work; nothing is returned, without a log, if it is
    // canceled.
    static std::optional<SLevelSceneData> Prepare(const std::string& strPath, formats::CProgress* pProgress = nullptr);

    // The same for the open container of the .grf file at strPath, with
    // textures that are already loaded. Both must outlive the scene; pTextures
    // may be nullptr.
    static std::optional<SLevelSceneData> Prepare(const formats::CContainer& container, const std::string& strPath,
                                                  const toolkit::SLevelTextures* pTextures,
                                                  formats::CProgress* pProgress = nullptr);

    // Starts handing the data to the renderer. Returns false and logs the
    // reason if the renderer cannot be made or the level has no placements.
    bool BeginUpload(SLevelSceneData data);

    // Hands the next texture, model or helper copy to the renderer, and after
    // the last one the rest. The textures are decoded on a thread of their
    // own meanwhile; if the next one is not ready yet, this waits a moment and
    // returns. Returns true once everything is uploaded; only then may the
    // scene be drawn.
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

    // Prepare, BeginUpload and UploadNext at once, for the open container of
    // the .grf file at strPath. Both container and pTextures must outlive the
    // scene; pTextures may be nullptr. Returns false and logs the reason.
    bool Load(const formats::CContainer& container, const std::string& strPath,
              const toolkit::SLevelTextures* pTextures);

    // Hands the renderer on to the scene of the next level without its meshes
    // and textures, so that its shaders need not be built again. Afterwards the
    // scene can only be destroyed.
    std::unique_ptr<CSceneRenderer> TakeRenderer();

    // Draws into the viewport 0, 0, iWidth, iHeight of the bound target.
    // flTime counts seconds and moves the clouds.
    void Render(const SFlyCamera& camera, int iWidth, int iHeight, float flTime) const;

    SSceneHit Inspect(const SRay& ray) const;

    // The ray from camera through a point of the view, with flX from -1 at the
    // left to 1 at the right and flY from -1 at the bottom to 1 at the top;
    // flAspect is the width of the view by its height.
    static SRay GetViewRay(const SFlyCamera& camera, float flX, float flY, float flAspect);

    // The opposite: where the sphere at center with flRadius lies in the view
    // of camera with the aspect flAspect.
    static SViewCircle ProjectSphere(const SFlyCamera& camera, const SVector3& center, float flRadius, float flAspect);

    // The line from from to to in the view of camera with the aspect flAspect;
    // nothing if all of it lies behind the camera.
    static std::optional<SViewLine> ProjectLine(const SFlyCamera& camera, const SVector3& from, const SVector3& to,
                                                float flAspect);

    // The sphere around the selected placement, as it lies now; nothing
    // without a selection.
    std::optional<SBounds> GetSelectedSphere() const;

    // The same for the placement at uPlacement of SLevel::vecPlacements.
    SBounds GetPlacementSphere(std::size_t uPlacement) const;

    // The middle of the placement at uPlacement of the region
    // (toolkit::SLevelStructure::vecPlacements) in the view of camera;
    // nothing if it has no model or lies behind the camera.
    std::optional<SViewCircle> ProjectPlacement(const SFlyCamera& camera, std::size_t uPlacement, float flAspect) const;

    // Lines between the middles of pairs of placements of the region
    // (toolkit::SLevelStructure::vecPlacements) in the view of camera; pairs
    // with a placement without a model or wholly behind the camera are left
    // out.
    std::vector<SViewLine> ProjectLinks(const SFlyCamera& camera,
                                        const std::vector<std::pair<std::size_t, std::size_t>>& vecLinks,
                                        float flAspect) const;

    // camera, moved along its view so that sphere fills about half of the
    // height of the view.
    static SFlyCamera FrameSphere(SFlyCamera camera, const SBounds& sphere);

    // The same after turning camera towards the sphere, as when flying there.
    static SFlyCamera FaceSphere(SFlyCamera camera, const SBounds& sphere);

    // A line about one placement (position in SLevel::vecPlacements): name,
    // position and how it lies on the surface. strName, if given, names it
    // instead of its model.
    std::string DescribePlacement(std::size_t uPlacement, const std::string& strName = {}) const;

    // The colors of objects the game does not draw, of trigger volumes and of
    // the selection; also for what is shown already.
    void SetColors(const SLevelColors& colors);

    // Lays a see-through copy in the selection color over the placement at
    // uPlacement of SLevel::vecPlacements while it is shown; nothing for none.
    void SetSelected(std::optional<std::size_t> uPlacement);

    std::optional<std::size_t> GetSelected() const
    {
        return m_selected;
    }

    // The position in SLevel::vecPlacements of the placement at uPlacement of
    // the region (toolkit::SLevelStructure::vecPlacements); nothing if it has
    // no model to draw.
    std::optional<std::size_t> FindPlacement(std::size_t uPlacement) const;

    // A line about a point of the surface and the flat objects lying there.
    std::string DescribeGround(const SVector3& point) const;

    // Looks at the first visible placement of a model whose name contains
    // strObject (ignoring case), else from above at the middle of the level.
    SFlyCamera GetStartCamera(const std::string& strObject) const;

    const SLevel& GetLevel() const
    {
        return m_level;
    }

    // Placements drawn with the current settings.
    std::size_t GetShownPlacements() const
    {
        return m_uShownPlacements;
    }

    // Heights of the terrain surface, nullptr without one.
    const CMeshHeights* GetGround() const
    {
        return m_ground ? &*m_ground : nullptr;
    }

    // True if the level names a terrain file that could be read.
    bool HasTerrain() const
    {
        return m_level.terrain.has_value();
    }

    // True if a surface could be built from the terrain.
    bool HasSurface() const
    {
        return m_terrainLook.has_value();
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

    // True if the placement at uPlacement of SLevel::vecPlacements is drawn
    // with the current settings.
    bool IsShown(std::size_t uPlacement) const;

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

    // Position in ROTATION_CONVENTIONS.
    std::size_t GetConvention() const
    {
        return m_uConvention;
    }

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
        // The surface itself, to find where the camera looks at it.
        SMesh surface;
    };

    // Lays the flat objects onto the surface and builds the grid without one.
    static void PrepareTerrain(SLevelSceneData& data, formats::CProgress* pProgress);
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
    // The flat objects laid onto the surface at point, the one on top first.
    std::vector<std::size_t> FindLaid(const SVector3& point) const;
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
    // Draws the background for a camera at eye and returns the matching fog.
    SFog DrawBackground(const SFlyCamera& camera, float flAspect, float flTime) const;

    // Never null until TakeRenderer.
    std::unique_ptr<CSceneRenderer> m_upRenderer;
    // Loaded by the scene itself, nothing if the level has no texture files.
    std::unique_ptr<toolkit::SLevelTextures> m_upTextures;
    // The textures used: m_upTextures or those handed over; may be nullptr.
    const toolkit::SLevelTextures* m_pTextures = nullptr;
    SLevel m_level;
    // Between BeginUpload and the end of the upload: what is still to upload.
    std::optional<SLevelSceneData> m_pending;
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
    // Per level model: the sphere around it before it is placed.
    std::vector<SBounds> m_vecModelBounds;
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
    SLevelColors m_colors;
    ERenderStyle m_eStyle = ERenderStyle::TEXTURED;
    std::size_t m_uConvention = 0;
    bool m_bShowHidden = false;
    bool m_bShowTriggers = false;
    bool m_bAtmosphere = true;
    bool m_bRelief = true;
    ETerrainView m_eTerrainView = ETerrainView::OFF;
    EBoxView m_eBoxView = EBoxView::OFF;
    // Nothing if there is no surface.
    std::optional<STerrainLook> m_terrainLook;
    // Per placement: it is a flat terrain object that the surface carries.
    std::vector<bool> m_vecDraped;
    // Heights of the surface in m_terrainLook.
    std::optional<CMeshHeights> m_ground;
    std::size_t m_uSkyTexture = NO_TEXTURE;
};

} // namespace amber
