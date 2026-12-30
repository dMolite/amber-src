/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    trigger_fixture.hpp
 * Purpose: A level with one trigger, its sounds in archives and a loopback
 *          device, to play them without an output.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "audio/audio_device.hpp"
#include "engine/level_sounds.hpp"
#include "engine/trigger_sounds.hpp"
#include "formats/audio.hpp"
#include "support/audio_archive.hpp"
#include "support/temporary_folder.hpp"
#include "toolkit/files.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace amber::tests
{

namespace formats = amber::formats;
namespace toolkit = amber::toolkit;

inline constexpr std::uint32_t SAMPLE_RATE = 48000;
inline constexpr amber::SVector3 CENTER{0.0F, 0.0F, 0.0F};
inline constexpr amber::SVector3 OUTSIDE{20.0F, 0.0F, 0.0F};
inline constexpr float RADIUS = 10.0F;
// Both bytes of the samples of the sounds One and Two; Quiet has half of it.
inline constexpr std::uint8_t LEVEL = 0x10;

using Content = decltype(formats::SValue::content);
using Properties = std::vector<std::pair<std::string, Content>>;

// Adds the values to the table and returns their numbers.
inline formats::ValueGroup AddValues(formats::SValueTable& table, const Properties& properties)
{
    formats::ValueGroup group;
    for (const auto& [strName, content] : properties)
    {
        table.vecStrings.push_back({strName, 1});
        group.push_back(static_cast<std::uint32_t>(table.vecValues.size()));
        table.vecValues.push_back({static_cast<std::uint32_t>(table.vecStrings.size() - 1), 0, content});
    }
    return group;
}

// A level with one trigger at 0 and an object named Horn beside it.
class CTriggerFixture
{
public:
    // The groups Action00 and so on, in the wrong order as in the files.
    explicit CTriggerFixture(const std::vector<Properties>& vecActions)
    {
        std::vector<std::uint8_t> vecData =
            audio::MakeArchive({MakeSecond(LEVEL), MakeSecond(LEVEL), MakeSecond(LEVEL / 2)});
        SetId(vecData, 0, "One");
        SetId(vecData, 1, "Two");
        SetId(vecData, 2, "Quiet");
        std::string strError;
        for (const char* pArchive : {"ambient.tpa", "Effects.tpa", "Stream.tpa"})
        {
            REQUIRE(toolkit::WriteWholeFile(m_folder.Get() / pArchive, vecData, strError));
        }
        REQUIRE(m_device.OpenLoopback(SAMPLE_RATE));
        m_device.SetListener(CENTER, {0.0F, 1.0F, 0.0F});
        m_sounds.Open(toolkit::PathToUtf8(m_folder.Get() / "level.grf"));
        for (int i = 0; i < 1000 && m_sounds.IsLoading(); ++i)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            m_sounds.Update();
        }
        REQUIRE_FALSE(m_sounds.IsLoading());

        formats::SValueTable& table = m_structure.table;
        AddValues(table, {{"unused", false}});
        Properties groups;
        for (std::size_t i = vecActions.size(); i-- > 0;)
        {
            groups.emplace_back("Action0" + std::to_string(i), AddValues(table, vecActions[i]));
        }
        const formats::ValueGroup set = AddValues(table, {{"Set", AddValues(table, groups)}});
        toolkit::SLevelPlacement trigger;
        trigger.strClass = "CLocationTrigger";
        trigger.placement.uPropertySet = set[0];
        trigger.placement.position = CENTER;
        toolkit::SLevelPlacement horn;
        horn.strName = "Horn";
        horn.bNamed = true;
        horn.placement.position = {-3.0F, 0.0F, 0.0F};
        m_structure.vecPlacements = {trigger, horn};
        m_triggers = toolkit::ReadLevelTriggers(m_structure);
    }

    bool Play(std::size_t uPlacement = 0)
    {
        return m_player.Play(m_structure, m_triggers, uPlacement, &m_volume);
    }

    // The same trigger once more; returns its placement.
    std::size_t AddCopy()
    {
        m_structure.vecPlacements.push_back(m_structure.vecPlacements[0]);
        m_triggers = toolkit::ReadLevelTriggers(m_structure);
        return m_structure.vecPlacements.size() - 1;
    }

    void Fire(std::size_t uPlacement = 0)
    {
        m_player.Fire(m_structure, m_triggers, uPlacement, &m_volume);
    }

    // The loudest sample of each side after so many seconds in small steps.
    std::pair<int, int> Hear(double dSeconds, const amber::SVector3& listener = CENTER)
    {
        constexpr double STEP = 0.05;
        std::pair<int, int> peaks(0, 0);
        for (double dTime = 0.0; dTime < dSeconds - (STEP / 2.0); dTime += STEP)
        {
            m_sounds.Update();
            m_player.Update(listener, STEP);
            const std::vector<std::int16_t> vecSamples = m_device.Render(static_cast<std::size_t>(SAMPLE_RATE * STEP));
            peaks = {0, 0};
            for (std::size_t i = 0; i + 1 < vecSamples.size(); i += 2)
            {
                peaks.first = std::max(peaks.first, std::abs(static_cast<int>(vecSamples[i])));
                peaks.second = std::max(peaks.second, std::abs(static_cast<int>(vecSamples[i + 1])));
            }
        }
        return peaks;
    }

    amber::tests::CTemporaryFolder m_folder{"trigger_sounds"};
    amber::CAudioDevice m_device;
    amber::CLevelSounds m_sounds{m_device};
    amber::CTriggerSounds m_player{m_sounds};
    toolkit::SLevelStructure m_structure;
    toolkit::SLevelTriggers m_triggers;
    amber::STriggerVolume m_volume{.flScale = RADIUS};

private:
    // One second of a constant level.
    static std::vector<std::uint8_t> MakeSecond(std::uint8_t uLevel)
    {
        constexpr std::uint32_t RATE = 22050;
        return audio::MakeBlock({.uSampleRate = RATE,
                                 .uStoredSize = RATE * 2,
                                 .uUnpackedSize = RATE * 2,
                                 .vecSoundData = std::vector<std::uint8_t>(RATE * std::size_t{2}, uLevel)});
    }

    static void SetId(std::vector<std::uint8_t>& vecData, std::size_t uEntry, const std::string& strName)
    {
        amber::tests::SetU32(vecData, audio::HEADER + (uEntry * audio::ENTRY), formats::SoundNameId(strName));
    }
};

inline Properties Speech(const std::string& strSound)
{
    return {{"ActionType", std::int32_t{0}}, {"Sample", strSound}};
}

inline Properties Music(const std::string& strSound)
{
    return {{"ActionType", std::int32_t{2}}, {"Sample", strSound}};
}

} // namespace amber::tests
