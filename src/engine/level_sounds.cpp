/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    level_sounds.cpp
 * Purpose: Archives and playing sounds of a level, see level_sounds.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "engine/level_sounds.hpp"

#include "audio/audio_device.hpp"
#include "core/log.hpp"
#include "formats/text.hpp"
#include "toolkit/files.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <format>
#include <iterator>
#include <string_view>
#include <utility>
#include <vector>

namespace amber
{

CLevelSounds::~CLevelSounds()
{
    Close();
}

void CLevelSounds::Open(const std::string& strLevelPath)
{
    Close();
    const std::vector<std::filesystem::path> vecWanted =
        toolkit::FindLevelArchives(toolkit::PathFromUtf8(strLevelPath), {});
    std::vector<std::filesystem::path> vecOpen;
    for (const toolkit::SAudioFile& archive : m_sounds.GetArchives())
    {
        vecOpen.push_back(archive.path);
    }
    toolkit::SArchiveChange change = toolkit::ChangeArchives(m_sounds, vecOpen, vecWanted);
    for (const std::filesystem::path& path : change.vecClose)
    {
        m_sounds.Remove(path);
    }
    if (vecWanted.empty())
    {
        LogWarning("There are no sound archives (.tpa) beside the level");
    }
    if (change.vecLoad.empty())
    {
        return;
    }
    m_progress.Start(change.vecLoad.size());
    m_loadTime = CStopwatch();
    m_loading = std::async(std::launch::async, [this, vecPaths = std::move(change.vecLoad)]
                           { return toolkit::ReadAudioFiles(vecPaths, m_progress); });
}

void CLevelSounds::Close()
{
    StopAll();
    StopLoading();
}

void CLevelSounds::StopLoading()
{
    if (IsLoading())
    {
        m_progress.Cancel();
        // Waits for the thread, because it comes from std::async. Not get: that
        // would throw an error of the thread, also in the destructor.
        m_loading = {};
    }
}

void CLevelSounds::Update()
{
    std::erase_if(m_playing, [](const SPlaying& playing) { return !playing.source.IsPlaying(); });
    const SSoundSpace space = m_audio.GetSpace();
    for (SPlaying& playing : m_playing)
    {
        playing.source.UpdateSpace(space);
    }
    if (!IsLoading() || m_loading.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
    {
        return;
    }
    toolkit::SAudioFilesRead read = m_loading.get();
    for (const std::string& strError : read.vecErrors)
    {
        LogWarning("Cannot open the sound archive {}", strError);
    }
    for (toolkit::SAudioFile& archive : read.vecArchives)
    {
        m_sounds.Add(std::move(archive));
    }
    LogInfo("{} sounds from {} archives, read in {:.0f} ms", m_sounds.GetSoundCount(), m_sounds.GetArchives().size(),
            m_loadTime.GetMilliseconds());
}

bool CLevelSounds::HasOutput() const
{
    return m_audio.HasOutput();
}

bool CLevelSounds::CanPlay() const
{
    if (!m_audio.HasOutput())
    {
        LogWarning("There is no sound output");
        return false;
    }
    if (IsLoading())
    {
        LogWarning("The sound archives are still loading");
        return false;
    }
    return true;
}

CLevelSounds::SoundId CLevelSounds::Play(const std::string& strName, const SSoundOptions& options)
{
    return PlaySound(formats::SoundNameId(strName), strName, options);
}

CLevelSounds::SoundId CLevelSounds::PlayById(std::uint32_t uSoundId, const SSoundOptions& options)
{
    return PlaySound(uSoundId, std::format("{:08X}", uSoundId), options);
}

CLevelSounds::SoundId CLevelSounds::PlaySound(std::uint32_t uSoundId, const std::string& strName,
                                              const SSoundOptions& options)
{
    if (!CanPlay())
    {
        return 0;
    }
    std::vector<toolkit::SSoundPlace> places;
    std::ranges::copy_if(m_sounds.Find(uSoundId), std::back_inserter(places),
                         [&](const toolkit::SSoundPlace& candidate)
                         {
                             return options.strArchive.empty() ||
                                    formats::EqualsIgnoringCase(toolkit::GetArchiveName(m_sounds.GetArchive(candidate)),
                                                                options.strArchive);
                         });
    if (places.empty())
    {
        LogWarning("{} has a sound '{}'",
                   options.strArchive.empty() ? "No archive" : std::format("No archive {}", options.strArchive),
                   strName);
        return 0;
    }
    const auto place = std::ranges::find_if(places, [this](const toolkit::SSoundPlace& candidate)
                                            { return m_sounds.GetSound(candidate).has_value(); });
    if (place == places.end())
    {
        LogWarning("Sound '{}' is damaged", strName);
        return 0;
    }
    const toolkit::SAudioFile& archive = m_sounds.GetArchive(*place);
    std::string strError;
    const auto samples = toolkit::ReadSamples(archive, place->uIndex, strError);
    if (!samples)
    {
        LogWarning("Cannot read sound '{}': {}", strName, strError);
        return 0;
    }
    const formats::SSoundBlock& sound = *m_sounds.GetSound(*place);
    const std::optional<SVector3>& position = options.position;
    SPlaying& playing = m_playing.emplace_back();
    const bool bPlays =
        playing.buffer.Load(*samples, sound.uSampleRate, sound.uChannels,
                            position ? ESoundUse::IN_SPACE : ESoundUse::FLAT) &&
        // First, so that a quiet sound does not start loud.
        playing.source.SetVolume(options.flVolume) && playing.source.SetLooped(options.bLooped) &&
        (position ? playing.source.PlayAt(playing.buffer, *position, options.flAttenuation, m_audio.GetSpace())
                  : playing.source.Play(playing.buffer));
    if (!bPlays)
    {
        m_playing.pop_back();
        return 0;
    }
    const std::string strPlaying = std::format(
        "Playing '{}' from {}, {:.2f} s, {}{}", strName, toolkit::GetArchiveName(archive), playing.buffer.GetLength(),
        toolkit::DescribeSoundFormat(sound),
        position ? std::format(", at {:.2f} {:.2f} {:.2f}", position->flX, position->flY, position->flZ) : "");
    if (options.bByLevel)
    {
        LogDebug("{}", strPlaying);
    }
    else
    {
        LogInfo("{}", strPlaying);
    }
    if (places.size() > 1 && !options.bByLevel)
    {
        LogInfo("  {} archives have a sound of this name", places.size());
    }
    playing.strName = strName;
    playing.bLooped = options.bLooped;
    playing.uId = ++m_uLastId;
    AddSubtitles(playing.uId, sound);
    return playing.uId;
}

void CLevelSounds::AddSubtitles(SoundId uId, const formats::SSoundBlock& sound)
{
    for (const formats::SSubtitleLine& line : sound.vecLines)
    {
        std::string strText = formats::Windows1252ToUtf8(line.strText);
        // The archives break lines this way.
        std::ranges::replace(strText, '\r', '\n');
        m_subtitles.Add({.strText = std::move(strText),
                         .dSeconds = line.uDuration * formats::SUBTITLE_SECONDS_PER_UNIT,
                         .uOwner = uId});
    }
}

bool CLevelSounds::IsPlaying(SoundId uId) const
{
    const auto it = std::ranges::find(m_playing, uId, &SPlaying::uId);
    return it != m_playing.end() && it->source.IsPlaying();
}

std::vector<SPlayingSound> CLevelSounds::GetPlaying() const
{
    std::vector<SPlayingSound> vecPlaying;
    for (const SPlaying& playing : m_playing)
    {
        if (playing.source.IsPlaying())
        {
            vecPlaying.push_back({.uId = playing.uId,
                                  .strName = playing.strName,
                                  .dPosition = playing.source.GetPosition(),
                                  .dLength = playing.buffer.GetLength(),
                                  .bLooped = playing.bLooped,
                                  .flVolume = playing.source.GetHeardVolume()});
        }
    }
    return vecPlaying;
}

void CLevelSounds::SetVolume(SoundId uId, float flVolume)
{
    if (const auto it = std::ranges::find(m_playing, uId, &SPlaying::uId); it != m_playing.end())
    {
        it->source.SetVolume(flVolume);
    }
}

void CLevelSounds::Stop(SoundId uId)
{
    if (std::erase_if(m_playing, [uId](const SPlaying& playing) { return playing.uId == uId; }) > 0)
    {
        m_subtitles.Remove(uId);
    }
}

void CLevelSounds::StopAll()
{
    m_playing.clear();
    m_subtitles.Clear();
}

} // namespace amber
