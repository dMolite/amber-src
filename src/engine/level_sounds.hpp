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
#include "engine/text_queue.hpp"
#include "formats/audio.hpp"
#include "formats/progress.hpp"
#include "math/vector.hpp"
#include "toolkit/sound_collection.hpp"

#include <cstddef>
#include <cstdint>
#include <future>
#include <list>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace amber
{

class CAudioDevice;

// How CLevelSounds plays a sound.
struct SSoundOptions
{
    // The place in the world it comes from; nothing for a flat sound.
    std::optional<SVector3> position{};
    // How fast it gets quieter with the distance, see CSoundSource::PlayAt.
    float flAttenuation = 1.0F;
    // The name of the only archive to look in, without regard to case; empty for
    // the first archive that has the sound.
    std::string_view strArchive{};
    // From 0 to 1.
    float flVolume = 1.0F;
    // It starts over at its end until it is stopped.
    bool bLooped = false;
    // The level plays it, nobody asked for it: the log names it only among the
    // debug messages.
    bool bByLevel = false;
};

// A sound that plays, for a list.
struct SPlayingSound
{
    std::uint64_t uId = 0;
    std::string strName;
    // In seconds from its start.
    double dPosition = 0.0;
    double dLength = 0.0;
    bool bLooped = false;
    // See CSoundSource::GetHeardVolume.
    float flVolume = 1.0F;
};

class CLevelSounds
{
public:
    // Names a sound that plays, never used twice; 0 is none.
    using SoundId = std::uint64_t;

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

    // To be called once per frame, after the listener of the device has moved:
    // takes over the archives once they are read, lets go of the sounds that are
    // over and pans the others.
    void Update();

    // To be called once per frame while the sounds are not paused.
    void UpdateSubtitles(double dSeconds)
    {
        m_subtitles.Update(dSeconds);
    }

    // The line of speech to show now, in UTF-8 and empty for none. The lines of
    // a sound wait until those of the sounds before it have had their time, and
    // they stay for theirs when the sound is over; those of a stopped one go.
    const std::string& GetSubtitle() const
    {
        return m_subtitles.GetText();
    }

    bool HasOutput() const;

    // Whether there is an output and the archives are read; logs the reason if
    // not.
    bool CanPlay() const;

    // Plays the sound of this name beside those that play already. Returns 0
    // and logs the reason if it cannot.
    SoundId Play(const std::string& strName, const SSoundOptions& options = {});

    // The same for a sound whose name is not known, by its ID in the archives.
    SoundId PlayById(std::uint32_t uSoundId, const SSoundOptions& options = {});

    // False once the sound is over.
    bool IsPlaying(SoundId uId) const;

    // From 0 to 1. Does nothing for a sound that is over.
    void SetVolume(SoundId uId, float flVolume);

    // Safe to call for a sound that is over.
    void Stop(SoundId uId);

    void StopAll();

    // In the order in which they started.
    std::vector<SPlayingSound> GetPlaying() const;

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
        SoundId uId = 0;
        std::string strName;
        bool bLooped = false;
        // Before the source, so that it goes it, which holds the buffer.
        CSoundBuffer buffer;
        CSoundSource source;
    };

    SoundId PlaySound(std::uint32_t uSoundId, const std::string& strName, const SSoundOptions& options);
    void AddSubtitles(SoundId uId, const formats::SSoundBlock& sound);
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
    SoundId m_uLastId = 0;
    CTextQueue m_subtitles;
};

} // namespace amber
