/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    level_sounds.hpp
 * Purpose: The sounds of the open level: loads the audio archives beside it in
 *          the background and plays sounds from them by name.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "audio/sound_buffer.hpp"
#include "audio/sound_source.hpp"
#include "core/stopwatch.hpp"
#include "formats/progress.hpp"
#include "math/vector.hpp"
#include "toolkit/sound_collection.hpp"

#include <cstddef>
#include <future>
#include <list>
#include <optional>
#include <string>

namespace amber
{

class CAudioDevice;

class CLevelSounds
{
public:
    // The device must outlive this object and stay open until it is gone.
    explicit CLevelSounds(const CAudioDevice& audio) : m_audio(audio)
    {
    }
    // Stops all sounds and waits for the archive that is being read.
    ~CLevelSounds();

    CLevelSounds(const CLevelSounds&) = delete;
    CLevelSounds& operator=(const CLevelSounds&) = delete;
    CLevelSounds(CLevelSounds&&) = delete;
    CLevelSounds& operator=(CLevelSounds&&) = delete;

    // Reads the archives beside the level file (UTF-8 path) on another thread.
    // Those that are open already stay, the others are closed.
    void Open(const std::string& strLevelPath);

    // Stops all sounds and a loading that still runs. The archives stay open
    // for the next level.
    void Close();

    // To be called once per frame: takes over the archives once they are read
    // and lets go of the sounds that are over.
    void Update();

    // Plays the sound of this name beside those that play already, flat or, with
    // a position, at this place in the world. Returns false and logs the reason.
    bool Play(const std::string& strName, const std::optional<SVector3>& position = std::nullopt);

    void StopAll();

    std::size_t GetPlayingCount() const
    {
        return m_playing.size();
    }

    bool IsLoading() const
    {
        return m_loading.valid();
    }

    const toolkit::CSoundCollection& GetSounds() const
    {
        return m_sounds;
    }

private:
    struct SPlaying
    {
        // First, so that it goes after the source, which holds it.
        CSoundBuffer buffer;
        CSoundSource source;
    };

    void StopLoading();

    const CAudioDevice& m_audio;
    toolkit::CSoundCollection m_sounds;
    formats::CProgress m_progress;
    CStopwatch m_loadTime;
    // Valid from Open until Update takes the result. After m_progress, which
    // the thread uses.
    std::future<toolkit::SAudioFilesRead> m_loading;
    // A list, because a sound must not move while it plays.
    std::list<SPlaying> m_playing;
};

} // namespace amber
