/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    debug_overlay.hpp
 * Purpose: The debug overlay: a bar at the top with a button for each of its
 *          windows, which show the times of the frames, the hardware, the
 *          placements of the level and more.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "core/frame_statistics.hpp"
#include "math/vector.hpp"
#include "render/scene_renderer.hpp"
#include "ui/details_view.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace amber
{

class CModelViewer;
class CAudioDevice;
class CLevelSounds;
class CLevelTriggers;
class CRenderContext;
class CTexture;
class CTriggerSounds;
class CWorldViewer;
struct SViewSettings;
struct STriggerState;

namespace toolkit
{
struct STriggerRule;
}

// What the engine measured, in the times of the last whole second.
struct SFrameReport
{
    double dFramesPerSecond = 0.0;
    SFrameTimes frame;
    SFrameTimes update;
    SFrameTimes render;
    SFrameTimes worldGpu;
    SFrameTimes overlayGpu;
    // What the viewers drew in the last frame.
    SDrawCounts drawCounts;
};

struct STimeRow
{
    const char* szName;
    const char* szTooltip;
    SFrameTimes times;
};

// The times of the report with their names, for a table.
std::array<STimeRow, 5> GetTimeRows(const SFrameReport& report);

std::string DescribeDrawCounts(const SDrawCounts& counts);

// When the trigger fires, how often it already did and whether it still can.
std::string DescribeTriggerState(const toolkit::STriggerRule& rule, const STriggerState& state);

// Draws into the frame of Dear ImGui that has begun. Whether the overlay is
// open and who gets the mouse is up to the engine. It starts with the bar
// alone and keeps the windows open that were chosen, also while it is closed.
class CDebugOverlay
{
public:
    // The first seven must outlive the overlay; it switches V-Sync, changes the
    // settings of the view, stops sounds, plays those of triggers and lets the
    // triggers start over.
    CDebugOverlay(CRenderContext& renderContext, const CAudioDevice& audio, CLevelSounds& sounds,
                  CTriggerSounds& triggerSounds, CLevelTriggers& levelTriggers, SViewSettings& viewSettings,
                  const SFrameReport& report, std::string strVersion);

    // Forgets what it knows of the level; call it before another one opens.
    void Reset();

    // With the level or the model shown, nullptr for none. Choosing a placement
    // selects it in the level and flies there. bLocation shows where the camera
    // is in the level, see DrawCorner.
    void Draw(CWorldViewer* pWorld, const CModelViewer* pViewer, bool bLocation = false);

    // A loudspeaker at each trigger with sounds, behind all windows; picture
    // may be empty. With bPoint the mouse can point at them.
    void DrawSounds(const CWorldViewer& world, const CTexture& picture, bool bPoint);

    // The trigger of the loudspeaker under the mouse in the last frame, as a
    // position in the level structure.
    std::optional<std::size_t> GetPointedSound() const
    {
        return m_pointedSound;
    }

    // Call it for a frame without loudspeakers.
    void ForgetPointedSound()
    {
        m_pointedSound.reset();
    }

    // The frame rate and below it a location, if given, at the top right,
    // behind all windows. Draw shows them too; this is for a closed overlay.
    void DrawCorner(bool bFrameRate, const std::optional<SVector3>& location);

    // Closes the menu of the bar before the next frame is drawn. Returns false
    // if it was not open.
    bool CloseMenu();

    // Opens the window of the selection. A new selection opens it by itself,
    // this also does for the one it had before.
    void ShowSelection()
    {
        m_bSelection = true;
    }

private:
    static constexpr std::size_t SEARCH_SIZE = 128;

    void DrawBar(const CWorldViewer* pWorld, const CModelViewer* pViewer);
    // The button Render with its menu: how the level or the model is shown.
    void DrawRenderMenu(const CWorldViewer* pWorld, const CModelViewer* pViewer);
    // Opens or closes the window of the selection when that has changed.
    void FollowSelection(const CWorldViewer* pWorld);
    // Where the next window stands the first time: at this part of the picture
    // below the bar and the frame rate, 0 for the left or upper edge and 1 for the right or lower
    // one.
    void PlaceNextWindow(float flX, float flY) const;

    // The windows.
    // The frame rate, the times of the frames and what the last one drew, with
    // the switch for V-Sync.
    void DrawPerformance();
    void DrawPlacements(CWorldViewer* pWorld);
    // Searches the placements by name or class.
    void DrawPlacementList(CWorldViewer& world);
    void DrawTriggers(CWorldViewer* pWorld);
    // The triggers that wait for the player or the start of the level, those
    // that fired last first.
    void DrawTriggerList(CWorldViewer& world);
    // What plays and what waits.
    void DrawSoundWindow(CWorldViewer* pWorld);
    void DrawSoundList(CWorldViewer& world);
    // The placement selected in the level.
    void DrawSelection(CWorldViewer* pWorld);
    // Whether the selected trigger notices the player and how often it fired;
    // nothing for a placement that is no trigger.
    void DrawTriggerState(const CWorldViewer& world);
    // The button that plays the sounds of the selected trigger; nothing for a
    // placement without sounds.
    void DrawTriggerSounds(const CWorldViewer& world);
    void DrawHardware();
    // With the keys of the model viewer or those of a level.
    void DrawHelp(bool bModels);

    CRenderContext& m_renderContext;
    const CAudioDevice& m_audio;
    CLevelSounds& m_sounds;
    CTriggerSounds& m_triggerSounds;
    CLevelTriggers& m_levelTriggers;
    SViewSettings& m_viewSettings;
    const SFrameReport& m_report;
    std::string m_strVersion;
    float m_flBarHeight = 0.0F;
    bool m_bMenuOpen = false;
    bool m_bCloseMenu = false;
    // The windows that are open.
    bool m_bPerformance = false;
    bool m_bPlacements = false;
    bool m_bTriggers = false;
    bool m_bSounds = false;
    // Lines of text at the top right that windows leave free.
    int m_iCornerLines = 1;
    bool m_bSelection = false;
    bool m_bHardware = false;
    bool m_bHelp = false;
    ui::CDetailsView m_detailsView;
    std::optional<std::size_t> m_shownSelection;
    std::optional<std::size_t> m_pointedSound;
    // The search text of the Placements window and the rows it finds,
    // positions in CWorldViewer::GetPlacementRows.
    std::array<char, SEARCH_SIZE> m_szSearch{};
    std::string m_strFoundFor;
    // Only triggers are listed; m_bFoundTriggersOnly is the setting of the
    // rows found.
    bool m_bTriggersOnly = false;
    bool m_bFoundTriggersOnly = false;
    std::vector<std::size_t> m_vecFound;
    bool m_bFoundValid = false;
    // The Triggers window lists all, not only those that fired or notice the
    // player.
    bool m_bAllTriggers = false;
};

} // namespace amber
